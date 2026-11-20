/*
 * Copyright (c) 2026 Eximietas Software Pvt Limited
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "ethernet_mac.h"

#include "ethernet_phy.h"
#include "stm32h753xx.h"
#include "system_stm32h7xx.h"
#include <stddef.h>
#include <string.h>

/* RM0433 requires at least four descriptors per DMA ring. */
#define ETH_DESCRIPTOR_COUNT 4U
/* Bound MDIO and DMA reset polling so peripheral failures do not hang startup. */
#define ETH_POLL_TIMEOUT 1000000U
#define ETH_LINK_POLL_INTERVAL_MS 100U
#define ETH_MTL_TXQEN_ENABLED (2U << 2U)
#define ETH_MTL_TXQ_SIZE_2048 (7U << 16U)

/* Receive descriptor word 3 ownership and completion fields. */
#define RDES3_OWN (1U << 31)
#define RDES3_IOC (1U << 30)
#define RDES3_LD (1U << 28)
#define RDES3_BUF1V (1U << 24)

/* Transmit descriptor word 3 fields for a single-buffer normal packet. */
#define TDES3_OWN (1U << 31)
#define TDES3_FD (1U << 29)
#define TDES3_LD (1U << 28)

typedef struct
{
    volatile uint32_t desc0;
    volatile uint32_t desc1;
    volatile uint32_t desc2;
    volatile uint32_t desc3;
} Ethernet_DmaDescriptor;

/* DMA-accessed memory resides in RAM_D1, outside DTCM, and is cache-line aligned. */
static volatile Ethernet_DmaDescriptor tx_descriptors[ETH_DESCRIPTOR_COUNT]
    __attribute__((aligned(32), section(".eth_dma")));
static volatile Ethernet_DmaDescriptor rx_descriptors[ETH_DESCRIPTOR_COUNT]
    __attribute__((aligned(32), section(".eth_dma")));
static uint8_t tx_buffers[ETH_DESCRIPTOR_COUNT][ETH_TX_BUFFER_SIZE]
    __attribute__((aligned(32), section(".eth_dma")));
static uint8_t rx_buffers[ETH_DESCRIPTOR_COUNT][ETH_RX_BUFFER_SIZE]
    __attribute__((aligned(32), section(".eth_dma")));

static Ethernet_Status ethernet_status;
static uint32_t rx_packet_count;
static uint32_t tx_descriptor_index;
static Ethernet_Speed ethernet_speed = ETHERNET_SPEED_100_MBPS;
static uint32_t ethernet_last_link_poll_cycle;
static bool ethernet_link_mode_valid;
static bool ethernet_link_speed_100m;

/* Convert a CPU pointer to the 32-bit address format used by the Ethernet DMA. */
static uint32_t Ethernet_Address(const volatile void *address)
{
    return (uint32_t)(uintptr_t)address;
}

/* Enable the Cortex-M7 cycle counter used to rate-limit PHY status polling. */
static void Ethernet_LinkPollTimerInit(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0U;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    ethernet_last_link_poll_cycle = 0U;
}

/* Update MAC speed and duplex while briefly stopping MAC frame acceptance. */
static void Ethernet_MAC_SetLinkMode(bool speed_100m, bool full_duplex)
{
    uint32_t maccr = ETH->MACCR;
    uint32_t enable_bits = maccr & (ETH_MACCR_TE | ETH_MACCR_RE);

    maccr &= ~(ETH_MACCR_TE | ETH_MACCR_RE |
               ETH_MACCR_FES | ETH_MACCR_DM);
    if (speed_100m)
    {
        maccr |= ETH_MACCR_FES;
    }
    if (full_duplex)
    {
        maccr |= ETH_MACCR_DM;
    }

    ETH->MACCR = maccr;
    __DMB();
    ETH->MACCR = maccr | enable_bits;
}

/* Set an RMII pin to AF11, push-pull, high speed, and no internal pull. */
static void GPIO_ConfigAlternate(GPIO_TypeDef *port, uint32_t pin)
{
    port->MODER &= ~(3U << (pin * 2U));
    port->MODER |= (2U << (pin * 2U));
    port->OTYPER &= ~(1U << pin);
    port->OSPEEDR |= (3U << (pin * 2U));
    port->PUPDR &= ~(3U << (pin * 2U));

    if (pin < 8U)
    {
        port->AFR[0] &= ~(0xFU << (pin * 4U));
        port->AFR[0] |= (11U << (pin * 4U));
    }
    else
    {
        port->AFR[1] &= ~(0xFU << ((pin - 8U) * 4U));
        port->AFR[1] |= (11U << ((pin - 8U) * 4U));
    }
}

/* Configure the NUCLEO-H753ZI RMII pin map and select RMII in SYSCFG. */
static void Ethernet_GPIO_Init(void)
{
    /* Enable the GPIO banks used by the board's RMII routing. */
    RCC->AHB4ENR |= RCC_AHB4ENR_GPIOAEN |
                    RCC_AHB4ENR_GPIOBEN |
                    RCC_AHB4ENR_GPIOCEN |
                    RCC_AHB4ENR_GPIOGEN;
    (void)RCC->AHB4ENR;

    GPIO_ConfigAlternate(GPIOA, 1U);  /* RMII_REF_CLK */
    GPIO_ConfigAlternate(GPIOA, 2U);  /* RMII_MDIO */
    GPIO_ConfigAlternate(GPIOA, 7U);  /* RMII_CRS_DV */
    GPIO_ConfigAlternate(GPIOC, 1U);  /* RMII_MDC */
    GPIO_ConfigAlternate(GPIOC, 4U);  /* RMII_RXD0 */
    GPIO_ConfigAlternate(GPIOC, 5U);  /* RMII_RXD1 */
    GPIO_ConfigAlternate(GPIOG, 11U); /* RMII_TX_EN */
    GPIO_ConfigAlternate(GPIOG, 13U); /* RMII_TXD0 */
    GPIO_ConfigAlternate(GPIOB, 13U); /* RMII_TXD1 */

    RCC->APB4ENR |= RCC_APB4ENR_SYSCFGEN;
    (void)RCC->APB4ENR;
    SYSCFG->PMCR &= ~SYSCFG_PMCR_EPIS_SEL;
    /* EPIS_SEL = 100b selects RMII, as specified by RM0433. */
    SYSCFG->PMCR |= (4U << SYSCFG_PMCR_EPIS_SEL_Pos);
}

/* Reset the Ethernet MAC/DMA logic; SWR clears itself when reset completes. */
static bool Ethernet_DMA_Reset(void)
{
    ETH->DMAMR |= ETH_DMAMR_SWR;
    for (uint32_t timeout = 0U; timeout < ETH_POLL_TIMEOUT; timeout++)
    {
        if ((ETH->DMAMR & ETH_DMAMR_SWR) == 0U)
        {
            return true;
        }
    }
    return false;
}

/* Clear the unused TX ring and give the RX buffers to DMA. */
static void Ethernet_DescriptorsInit(void)
{
    rx_packet_count = 0U;
    tx_descriptor_index = 0U;

    for (uint32_t i = 0U; i < ETH_DESCRIPTOR_COUNT; i++)
    {
        tx_descriptors[i].desc0 =
            Ethernet_Address(&tx_buffers[i][0]);
        tx_descriptors[i].desc1 = 0U;
        tx_descriptors[i].desc2 = 0U;
        tx_descriptors[i].desc3 = 0U;

        rx_descriptors[i].desc3 = 0U;
        rx_descriptors[i].desc0 =
            Ethernet_Address(&rx_buffers[i][0]);
        rx_descriptors[i].desc1 = 0U;
        rx_descriptors[i].desc2 = 0U;
        __DMB();
        rx_descriptors[i].desc3 = RDES3_OWN | RDES3_IOC | RDES3_BUF1V;
    }
}

/* Set up DMA bus mode, descriptor rings, burst lengths, and interrupts. */
static void Ethernet_DMA_Init(void)
{
    /* Enable address-aligned and mixed bursts on the system bus. */
    ETH->DMASBMR = ETH_DMASBMR_AAL | ETH_DMASBMR_MB;

    /*
     * Install contiguous descriptor-ring bases. In ring mode, the tail marks
     * the first descriptor not available to DMA, so the initial RX ring keeps
     * the final descriptor as its boundary slot.
     */
    ETH->DMACTDLAR = Ethernet_Address(&tx_descriptors[0]);
    ETH->DMACRDLAR = Ethernet_Address(&rx_descriptors[0]);
    ETH->DMACTDTPR =
        Ethernet_Address(&tx_descriptors[ETH_DESCRIPTOR_COUNT - 1U]);
    ETH->DMACRDTPR =
        Ethernet_Address(&rx_descriptors[ETH_DESCRIPTOR_COUNT - 1U]);
    /* Ring-length registers contain the descriptor count minus one. */
    ETH->DMACTDRLR = ETH_DESCRIPTOR_COUNT - 1U;
    ETH->DMACRDRLR = ETH_DESCRIPTOR_COUNT - 1U;

    /*
     * DSL=0 selects contiguous descriptors. Configure 32-beat bursts and
     * the RX buffer size in the register's shifted RBSZ field.
     */
    ETH->DMACCR = 0U;
    ETH->DMACTCR = (32U << ETH_DMACTCR_TPBL_Pos);
    ETH->DMACRCR = (32U << ETH_DMACRCR_RPBL_Pos) |
                   (ETH_RX_BUFFER_SIZE << ETH_DMACRCR_RBSZ_Pos);
    ETH->DMACIER = ETH_DMACIER_NIE | ETH_DMACIER_RIE |
                   ETH_DMACIER_TIE | ETH_DMACIER_AIE;
}

/* Configure transmit and receive queues to store-and-forward complete frames. */
static void Ethernet_MTL_Init(void)
{
    ETH->MTLTQOMR = ETH_MTLTQOMR_TSF |
                    ETH_MTL_TXQEN_ENABLED |
                    ETH_MTL_TXQ_SIZE_2048;
    /* Configure the RX queue size field along with receive store-and-forward. */
    ETH->MTLRQOMR = ETH_MTLRQOMR_RSF |
                    (7U << ETH_MTLRQOMR_RQS_Pos);
}

/* Set placeholder address/filter values and the default 100-Mbps full-duplex mode. */
static void Ethernet_MAC_Init(void)
{
    /* Enable hash/perfect filtering; no board MAC address or hash table is set yet. */
    ETH->MACPFR = ETH_MACPFR_HPF | ETH_MACPFR_HMC;
    ETH->MACA0HR = 0U;
    ETH->MACA0LR = 0U;
    ETH->MACWTR = 0U;
    ETH->MACTFCR = 0U;
    /* The selected speed mode is applied after PHY initialization. */
    ETH->MACCR = ETH_MACCR_DCRS | ETH_MACCR_ECRSFD |
                 ETH_MACCR_FES | ETH_MACCR_DM;
}

/* Configure the PHY and immediately apply a fixed mode or 100-Mbps auto default. */
bool Ethernet_SetSpeed(Ethernet_Speed speed)
{
    if (speed != ETHERNET_SPEED_AUTO &&
        speed != ETHERNET_SPEED_10_MBPS &&
        speed != ETHERNET_SPEED_100_MBPS)
    {
        return false;
    }

    if (ethernet_status.initialized && !EthernetPhy_SetSpeed(speed))
    {
        return false;
    }

    ethernet_speed = speed;
    ethernet_link_mode_valid = false;

    if (ethernet_status.initialized)
    {
        bool speed_100m = speed != ETHERNET_SPEED_10_MBPS;
        Ethernet_MAC_SetLinkMode(speed_100m, true);
        ethernet_last_link_poll_cycle = DWT->CYCCNT;
        if (speed != ETHERNET_SPEED_AUTO)
        {
            ethernet_link_mode_valid = true;
            ethernet_link_speed_100m = speed_100m;
        }
    }

    return true;
}

/* Poll auto-negotiation at most every 100 ms and apply its resolved speed. */
void Ethernet_UpdateLinkMode(void)
{
    if (!ethernet_status.initialized)
    {
        return;
    }

    uint32_t now = DWT->CYCCNT;
    uint32_t poll_interval =
        SystemCoreClock / (1000U / ETH_LINK_POLL_INTERVAL_MS);
    if ((uint32_t)(now - ethernet_last_link_poll_cycle) < poll_interval)
    {
        return;
    }
    ethernet_last_link_poll_cycle = now;

    EthernetPhy_Status phy_status = {0};
    EthernetPhy_GetStatus(&phy_status);
    if (!phy_status.initialized || !phy_status.link_up)
    {
        ethernet_link_mode_valid = false;
        return;
    }

    if (ethernet_speed == ETHERNET_SPEED_AUTO &&
        (!ethernet_link_mode_valid ||
        ethernet_link_speed_100m != phy_status.speed_100m)
       )
    {
        Ethernet_MAC_SetLinkMode(phy_status.speed_100m,
                                 phy_status.full_duplex);
        ethernet_link_speed_100m = phy_status.speed_100m;
        ethernet_link_mode_valid = true;
    }
}

/* Initialize RMII, DMA, MTL, and MAC; start traffic only after a successful PHY probe. */
bool Ethernet_Init(void)
{
    Ethernet_Status initial_status = {0};
    ethernet_status = initial_status;
    Ethernet_LinkPollTimerInit();

    Ethernet_GPIO_Init();

    RCC->AHB1ENR |= RCC_AHB1ENR_ETH1MACEN |
                    RCC_AHB1ENR_ETH1TXEN |
                    RCC_AHB1ENR_ETH1RXEN;
    (void)RCC->AHB1ENR;

    if (!Ethernet_DMA_Reset())
    {
        return false;
    }

    Ethernet_DescriptorsInit();
    Ethernet_DMA_Init();
    Ethernet_MTL_Init();
    Ethernet_MAC_Init();

    if (!EthernetPhy_Init(ethernet_speed))
    {
        return false;
    }

    Ethernet_MAC_SetLinkMode(ethernet_speed != ETHERNET_SPEED_10_MBPS, true);
    ethernet_link_mode_valid = false;
    ethernet_last_link_poll_cycle = DWT->CYCCNT;

    /* RM0433 58.9 starts the DMA before enabling MAC transmit and receive. */
    __DMB();
    ETH->DMACTCR |= ETH_DMACTCR_ST;
    ETH->DMACRCR |= ETH_DMACRCR_SR;
    ETH->MACCR |= ETH_MACCR_TE | ETH_MACCR_RE;
    ethernet_status.initialized = true;
    return true;
}

/* Copy MAC/DMA initialization status to the caller. */
void Ethernet_GetStatus(Ethernet_Status *status)
{
    if (status == NULL)
    {
        return;
    }

    *status = ethernet_status;
}

/* Count completed single-descriptor frames, return buffers to DMA, and advance its tail. */
uint32_t Ethernet_GetRxPacketCount(void)
{
    for (uint32_t i = 0U; i < ETH_DESCRIPTOR_COUNT; i++)
    {
        uint32_t status = rx_descriptors[i].desc3;
        if ((status & RDES3_OWN) == 0U && (status & RDES3_LD) != 0U)
        {
            __DMB();
            rx_packet_count++;
            rx_descriptors[i].desc3 = 0U;
            rx_descriptors[i].desc0 =
                Ethernet_Address(&rx_buffers[i][0]);
            rx_descriptors[i].desc1 = 0U;
            rx_descriptors[i].desc2 = 0U;
            __DMB();
            rx_descriptors[i].desc3 = RDES3_OWN | RDES3_IOC | RDES3_BUF1V;
            __DMB();

            /* Tail points one descriptor beyond the newly available descriptor. */
            uint32_t next = (i + 1U) % ETH_DESCRIPTOR_COUNT;
            ETH->DMACRDTPR = Ethernet_Address(&rx_descriptors[next]);
        }
    }
    return rx_packet_count;
}

/* Copy a complete Ethernet frame into a free DMA buffer and start transmission. */
bool Ethernet_SendFrame(const uint8_t *frame, uint16_t length)
{
    if (!ethernet_status.initialized || frame == NULL ||
        length < 14U || length > ETH_TX_BUFFER_SIZE)
    {
        return false;
    }

    uint32_t index = tx_descriptor_index;
    volatile Ethernet_DmaDescriptor *descriptor = &tx_descriptors[index];
    if ((descriptor->desc3 & TDES3_OWN) != 0U)
    {
        return false;
    }

    memcpy(&tx_buffers[index][0], frame, length);
    descriptor->desc0 = Ethernet_Address(&tx_buffers[index][0]);
    descriptor->desc1 = 0U;
    descriptor->desc2 = length;
    __DMB();
    descriptor->desc3 = TDES3_OWN | TDES3_FD | TDES3_LD;
    __DMB();

    uint32_t next = (index + 1U) % ETH_DESCRIPTOR_COUNT;
    ETH->DMACTDTPR = Ethernet_Address(&tx_descriptors[next]);
    tx_descriptor_index = next;
    return true;
}

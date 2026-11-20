/*
 * Copyright (c) 2026 Eximietas Software Pvt Limited
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdio.h>
#include <stddef.h>
#include <string.h>

#include "testapp_eth.h"
#include "ethernet_mac.h"
#include "ethernet_phy.h"
#include "stm32h753xx.h"
#include "system_stm32h7xx.h"

/* Change APP_ETHERNET_SPEED to AUTO or a forced 10/100 Mbps mode. */
#define APP_ETHERNET_SPEED ETHERNET_SPEED_AUTO
#define APP_ETHERNET_TX_INTERVAL_MS 1000U
#define APP_ETHERNET_TEST_FRAME_SIZE 60U
#define APP_ETHERNET_PAYLOAD_OFFSET 14U
#define APP_ETHERNET_TEST_ETHERTYPE 0x88B5U

static EthernetPhy_Status testapp_eth_last_phy_status;
static bool testapp_eth_status_reported;
static bool testapp_eth_tx_timer_started;
static uint32_t testapp_eth_last_tx_cycle;
static uint32_t testapp_eth_tx_sequence;

/* Report link transitions and negotiated-mode changes once per state change. */
static void TestAppEth_ReportLinkStatus(const EthernetPhy_Status *status)
{
    if (status == NULL || !status->initialized)
    {
        return;
    }

    bool changed = !testapp_eth_status_reported ||
                   status->link_up != testapp_eth_last_phy_status.link_up ||
                   (status->link_up &&
                    (status->speed_100m != testapp_eth_last_phy_status.speed_100m ||
                     status->full_duplex != testapp_eth_last_phy_status.full_duplex));
    if (!changed)
    {
        return;
    }

    if (status->link_up)
    {
        printf("[ETH] Link UP, %s duplex, %s Mbps\r\n",
               status->full_duplex ? "full" : "half",
               status->speed_100m ? "100" : "10");
    }
    else
    {
        printf("[ETH] Link DOWN; check cable and partner speed settings\r\n");
    }

    testapp_eth_last_phy_status = *status;
    testapp_eth_status_reported = true;
}

/* Send one broadcast test frame for capture by a directly connected PC. */
static void TestAppEth_SendTestFrame(void)
{
    static const uint8_t destination[6] =
        {0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU};
    static const uint8_t source[6] =
        {0x02U, 0x00U, 0x00U, 0x00U, 0x00U, 0x01U};
    uint8_t frame[APP_ETHERNET_TEST_FRAME_SIZE] = {0U};

    memcpy(&frame[0], destination, sizeof(destination));
    memcpy(&frame[6], source, sizeof(source));
    frame[12] = (uint8_t)(APP_ETHERNET_TEST_ETHERTYPE >> 8);
    frame[13] = (uint8_t)APP_ETHERNET_TEST_ETHERTYPE;
    (void)snprintf((char *)&frame[APP_ETHERNET_PAYLOAD_OFFSET],
                   APP_ETHERNET_TEST_FRAME_SIZE - APP_ETHERNET_PAYLOAD_OFFSET,
                   "H753ZI Ethernet test %lu",
                   (unsigned long)testapp_eth_tx_sequence);

    if (Ethernet_SendFrame(frame, sizeof(frame)))
    {
        printf("[ETH] Queued test frame #%lu\r\n",
               (unsigned long)testapp_eth_tx_sequence);
        testapp_eth_tx_sequence++;
    }
    else
    {
        printf("[ETH] Failed to queue test frame\r\n");
    }
}

bool TestAppEth_Init(void)
{
    Ethernet_Status mac_status = {0};
    EthernetPhy_Status phy_status = {0};

    if (!Ethernet_SetSpeed(APP_ETHERNET_SPEED) || !Ethernet_Init())
    {
        printf("[INIT] Ethernet MAC/PHY initialization FAILED\r\n");
        return false;
    }

    Ethernet_GetStatus(&mac_status);
    EthernetPhy_GetStatus(&phy_status);
    if (!mac_status.initialized || !phy_status.initialized)
    {
        printf("[INIT] Ethernet MAC/PHY initialization FAILED\r\n");
        return false;
    }

    printf("[INIT] Ethernet MAC/PHY initialization OK\r\n");
    testapp_eth_status_reported = false;
    testapp_eth_tx_timer_started = false;
    testapp_eth_tx_sequence = 0U;
    TestAppEth_ReportLinkStatus(&phy_status);
    return true;
}

void TestAppEth_Process(void)
{
    Ethernet_Status mac_status = {0};
    Ethernet_GetStatus(&mac_status);
    if (!mac_status.initialized)
    {
        return;
    }

    Ethernet_UpdateLinkMode();
    EthernetPhy_Status phy_status = {0};
    EthernetPhy_GetCachedStatus(&phy_status);
    TestAppEth_ReportLinkStatus(&phy_status);

    if (!phy_status.link_up)
    {
        testapp_eth_tx_timer_started = false;
    }
    else
    {
        uint32_t now = DWT->CYCCNT;
        uint32_t interval_cycles =
            (SystemCoreClock / 1000U) * APP_ETHERNET_TX_INTERVAL_MS;
        if (!testapp_eth_tx_timer_started)
        {
            testapp_eth_last_tx_cycle = now;
            testapp_eth_tx_timer_started = true;
        }
        else if ((uint32_t)(now - testapp_eth_last_tx_cycle) >= interval_cycles)
        {
            testapp_eth_last_tx_cycle = now;
            TestAppEth_SendTestFrame();
        }
    }

    /* The sample currently counts and recycles RX frames; it does not deliver payloads. */
    (void)Ethernet_GetRxPacketCount();
}

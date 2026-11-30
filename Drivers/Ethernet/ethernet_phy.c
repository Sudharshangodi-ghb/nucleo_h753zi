/*
 * Copyright (c) 2026 Eximietas Software Pvt Limited
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "ethernet_phy.h"

#include "stm32h753xx.h"
#include <stddef.h>

#define ETH_PHY_POLL_TIMEOUT 1000000U

#define PHY_REG_BMCR 0x00U
#define PHY_REG_BMSR 0x01U
#define PHY_REG_ID1 0x02U
#define PHY_REG_ID2 0x03U
#define PHY_REG_ADVERTISE 0x04U
#define PHY_REG_LAN8742_STATUS 0x1FU
#define PHY_BMCR_SPEED_SELECT (1U << 13)
#define PHY_BMCR_AUTONEG_ENABLE (1U << 12)
#define PHY_BMCR_POWER_DOWN (1U << 11)
#define PHY_BMCR_ISOLATE (1U << 10)
#define PHY_BMCR_AUTONEG_RESTART (1U << 9)
#define PHY_BMCR_DUPLEX_MODE (1U << 8)
#define PHY_ANAR_IEEE_8023 (1U << 0)
#define PHY_ANAR_10BASE_TX_FULL (1U << 6)
#define PHY_ANAR_100BASE_TX_FULL (1U << 8)
#define PHY_BMSR_LINK_STATUS (1U << 2)

static EthernetPhy_Status ethernet_phy_status;

/* Configure auto-negotiation or force a speed; supported modes are full duplex. */
static bool EthernetPhy_ConfigureSpeed(Ethernet_Speed speed)
{
    uint16_t control = 0U;
    if (speed == ETHERNET_SPEED_AUTO)
    {
        if (!EthernetPhy_Write(PHY_REG_ADVERTISE,
                               PHY_ANAR_IEEE_8023 |
                               PHY_ANAR_10BASE_TX_FULL |
                               PHY_ANAR_100BASE_TX_FULL))
        {
            return false;
        }
    }
    else if (speed != ETHERNET_SPEED_10_MBPS &&
             speed != ETHERNET_SPEED_100_MBPS)
    {
        return false;
    }

    if (!EthernetPhy_Read(PHY_REG_BMCR, &control))
    {
        return false;
    }

    control &= (uint16_t)~(PHY_BMCR_SPEED_SELECT |
                           PHY_BMCR_POWER_DOWN |
                           PHY_BMCR_ISOLATE |
                           PHY_BMCR_AUTONEG_ENABLE |
                           PHY_BMCR_AUTONEG_RESTART |
                           PHY_BMCR_DUPLEX_MODE);

    if (speed == ETHERNET_SPEED_AUTO)
    {
        control |= PHY_BMCR_AUTONEG_ENABLE | PHY_BMCR_AUTONEG_RESTART;
    }
    else
    {
        control |= PHY_BMCR_DUPLEX_MODE;
        if (speed == ETHERNET_SPEED_100_MBPS)
        {
            control |= PHY_BMCR_SPEED_SELECT;
        }
    }

    return EthernetPhy_Write(PHY_REG_BMCR, control);
}

/* Wait for the MAC's MDIO management transaction to finish or time out. */
static bool EthernetPhy_WaitForMdioIdle(void)
{
    for (uint32_t timeout = 0U; timeout < ETH_PHY_POLL_TIMEOUT; timeout++)
    {
        if ((ETH->MACMDIOAR & ETH_MACMDIOAR_MB) == 0U)
        {
            return true;
        }
    }

    return false;
}

/* Read one Clause 22 PHY register using this board's strapped PHY address. */
bool EthernetPhy_Read(uint16_t phy_reg, uint16_t *value)
{
    if (phy_reg > 31U || value == NULL ||
        !EthernetPhy_WaitForMdioIdle())
    {
        return false;
    }

    /* DIV42 assumes the project's current 64 MHz Ethernet peripheral clock. */
    ETH->MACMDIOAR = ETH_MACMDIOAR_CR_DIV42 |
                     ((uint32_t)ETH_PHY_ADDRESS << ETH_MACMDIOAR_PA_Pos) |
                     ((uint32_t)phy_reg << ETH_MACMDIOAR_RDA_Pos) |
                     ETH_MACMDIOAR_MOC_RD |
                     ETH_MACMDIOAR_MB;

    if (!EthernetPhy_WaitForMdioIdle())
    {
        return false;
    }

    *value = (uint16_t)(ETH->MACMDIODR & ETH_MACMDIODR_MD);
    return true;
}

/* Write one Clause 22 PHY register and wait for the MDIO transaction to finish. */
bool EthernetPhy_Write(uint16_t phy_reg, uint16_t value)
{
    if (phy_reg > 31U || !EthernetPhy_WaitForMdioIdle())
    {
        return false;
    }

    ETH->MACMDIODR = value;
    ETH->MACMDIOAR = ETH_MACMDIOAR_CR_DIV42 |
                     ((uint32_t)ETH_PHY_ADDRESS << ETH_MACMDIOAR_PA_Pos) |
                     ((uint32_t)phy_reg << ETH_MACMDIOAR_RDA_Pos) |
                     ETH_MACMDIOAR_MOC_WR |
                     ETH_MACMDIOAR_MB;
    return EthernetPhy_WaitForMdioIdle();
}

/* Read BMSR twice because its link-status bit is latched low. */
static bool EthernetPhy_ReadLinkStatus(bool *link_up)
{
    uint16_t bmsr = 0U;
    if (link_up == NULL ||
        !EthernetPhy_Read(PHY_REG_BMSR, &bmsr) ||
        !EthernetPhy_Read(PHY_REG_BMSR, &bmsr))
    {
        return false;
    }

    *link_up = (bmsr & PHY_BMSR_LINK_STATUS) != 0U;
    return true;
}

/* Read PHY identifiers, select the requested mode, and cache initial status. */
bool EthernetPhy_Init(Ethernet_Speed speed)
{
    EthernetPhy_Status initial_status = {0};
    ethernet_phy_status = initial_status;

    uint16_t id1 = 0U;
    uint16_t id2 = 0U;
    uint16_t special = 0U;
    bool link_up = false;
    if (!EthernetPhy_Read(PHY_REG_ID1, &id1) ||
        !EthernetPhy_Read(PHY_REG_ID2, &id2) ||
        !EthernetPhy_ConfigureSpeed(speed) ||
        !EthernetPhy_ReadLinkStatus(&link_up) ||
        !EthernetPhy_Read(PHY_REG_LAN8742_STATUS, &special))
    {
        return false;
    }

    ethernet_phy_status.initialized = true;
    ethernet_phy_status.phy_id1 = id1;
    ethernet_phy_status.phy_id2 = id2;
    ethernet_phy_status.link_up = link_up;
    ethernet_phy_status.full_duplex = (special & (1U << 4)) != 0U;
    ethernet_phy_status.speed_100m = (special & (1U << 3)) != 0U;
    return true;
}

/* Reconfigure the PHY at runtime and invalidate the previous negotiated state. */
bool EthernetPhy_SetSpeed(Ethernet_Speed speed)
{
    if (!ethernet_phy_status.initialized ||
        !EthernetPhy_ConfigureSpeed(speed))
    {
        return false;
    }

    ethernet_phy_status.link_up = false;
    return true;
}

/* Refresh PHY status; retain the cached snapshot if an MDIO read fails. */
void EthernetPhy_GetStatus(EthernetPhy_Status *status)
{
    if (status == NULL)
    {
        return;
    }

    uint16_t special = 0U;
    bool link_up = false;
    if (ethernet_phy_status.initialized &&
        EthernetPhy_ReadLinkStatus(&link_up) &&
        EthernetPhy_Read(PHY_REG_LAN8742_STATUS, &special))
    {
        ethernet_phy_status.link_up = link_up;
        ethernet_phy_status.full_duplex = (special & (1U << 4)) != 0U;
        ethernet_phy_status.speed_100m = (special & (1U << 3)) != 0U;
    }

    *status = ethernet_phy_status;
}

/* Copy the cached PHY snapshot for callers that do not need to poll MDIO. */
void EthernetPhy_GetCachedStatus(EthernetPhy_Status *status)
{
    if (status != NULL)
    {
        *status = ethernet_phy_status;
    }
}

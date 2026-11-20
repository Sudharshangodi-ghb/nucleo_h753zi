/*
 * Copyright (c) 2026 Eximietas Software Pvt Limited
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef ETHERNET_PHY_H
#define ETHERNET_PHY_H

#include <stdbool.h>
#include <stdint.h>

#include "ethernet_types.h"

/* LAN8742A Clause 22 PHY address selected by the board strap. */
#define ETH_PHY_ADDRESS 0U

typedef struct
{
    bool initialized;   /* True after PHY identifier and status reads succeed. */
    bool link_up;       /* True while the PHY reports an electrical link. */
    bool full_duplex;   /* Resolved duplex; valid when link_up is true. */
    bool speed_100m;    /* True for 100 Mbps, false for 10 Mbps. */
    uint16_t phy_id1;   /* Clause 22 PHY identifier register 1. */
    uint16_t phy_id2;   /* Clause 22 PHY identifier register 2. */
} EthernetPhy_Status;

/* Probe and configure the PHY after the MAC clock and MDIO interface are ready. */
bool EthernetPhy_Init(Ethernet_Speed speed);

/* Change PHY speed mode at runtime; all modes use full duplex. */
bool EthernetPhy_SetSpeed(Ethernet_Speed speed);

/* Read/write Clause 22 registers, with register numbers in the range 0..31. */
bool EthernetPhy_Read(uint16_t phy_reg, uint16_t *value);
bool EthernetPhy_Write(uint16_t phy_reg, uint16_t value);

/* Refresh and copy the cached link, speed, duplex, and PHY ID information. */
void EthernetPhy_GetStatus(EthernetPhy_Status *status);

/* Copy the last refreshed PHY status without another MDIO transaction. */
void EthernetPhy_GetCachedStatus(EthernetPhy_Status *status);

#endif /* ETHERNET_PHY_H */

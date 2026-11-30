/*
 * Copyright (c) 2026 Eximietas Software Pvt Limited
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef ETHERNET_TYPES_H
#define ETHERNET_TYPES_H

typedef enum
{
    ETHERNET_SPEED_AUTO = 0,  /* Auto-negotiate 10/100 Mbps, full duplex. */
    ETHERNET_SPEED_10_MBPS,   /* Force 10 Mbps, full duplex. */
    ETHERNET_SPEED_100_MBPS   /* Force 100 Mbps, full duplex. */
} Ethernet_Speed;

#endif /* ETHERNET_TYPES_H */

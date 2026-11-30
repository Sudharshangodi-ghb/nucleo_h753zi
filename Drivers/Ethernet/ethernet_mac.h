/*
 * Copyright (c) 2026 Eximietas Software Pvt Limited
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef ETHERNET_MAC_H
#define ETHERNET_MAC_H

#include <stdbool.h>
#include <stdint.h>

#include "ethernet_types.h"

/* Each receive buffer holds one maximum-size Ethernet frame. */
#define ETH_RX_BUFFER_SIZE 1536U
/* SendFrame copies no more than this payload size into a transmit buffer. */
#define ETH_TX_BUFFER_SIZE 1536U

typedef struct
{
    bool initialized;   /* True after the MAC/DMA have been started. */
} Ethernet_Status;

/* Configures RMII, MAC, MTL, DMA, and PHY; starts DMA and MAC traffic. */
bool Ethernet_Init(void);

/* Selects auto-negotiation or forced 10/100 Mbps full-duplex operation.
 * May be called before or after Ethernet_Init(). */
bool Ethernet_SetSpeed(Ethernet_Speed speed);

/* Polls PHY state on an interval and updates MAC speed/duplex when resolved. */
void Ethernet_UpdateLinkMode(void);

/* Copy MAC/DMA initialization status to the caller. */
void Ethernet_GetStatus(Ethernet_Status *status);

/* Reclaim completed RX descriptors and return a cumulative frame count. */
uint32_t Ethernet_GetRxPacketCount(void);

/* Queue one complete Ethernet frame; the MAC inserts the FCS and pads short frames. */
bool Ethernet_SendFrame(const uint8_t *frame, uint16_t length);

#endif /* ETHERNET_MAC_H */

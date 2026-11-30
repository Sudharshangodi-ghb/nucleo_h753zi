/*
 * Copyright (c) 2026 Eximietas Software Pvt Limited
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef TESTAPP_ETH_H
#define TESTAPP_ETH_H

#include <stdbool.h>

/* Initializes MAC/PHY link mode and reports the startup result.
 * The test speed is selected in testapp_eth.c. */
bool TestAppEth_Init(void);

/* Polls link state, sends one broadcast frame each second while linked,
 * and reclaims completed receive descriptors. */
void TestAppEth_Process(void);

#endif /* TESTAPP_ETH_H */

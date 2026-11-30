/*
 * Copyright (c) 2026 Eximietas Software Pvt Limited
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "app.h"

/* Firmware entry point. Initialization failure is trapped rather than reused. */
int main(void)
{
    if (App_Init() != APP_INIT_SUCCESS)
    {
        while (1)
        {
        }
    }

    App_Run();

    /* App_Run() is intended to run forever; retain a safe trap on return. */
    while (1)
    {
    }
}
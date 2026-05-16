//############################################################################
//
// FILE: lab_main_cpu1.c
//
// TITLE: Lab - Empty SysConfig Inter Processor Communications
//
// C2K ACADEMY URL: https://dev.ti.com/tirex/explore/node?node=AOpze8ebskysmgASY3VKSA__jEBbtmC__LATEST
//
//! \addtogroup academy_lab_list
//! <h1> Lab Solution on Inter Processor Communication (CPU1) </h1>
//!
//! The objective of this lab exercise is to demonstrate and become familiar
//! with the operation of the IPC module. We will be using the basic IPC
//! features to send data in both directions between CPU1 and CPU2. As in
//! the previous lab exercise, PWM2 will be configured to provide a 50 kHz
//! SOC signal to ADC-A. An End-of-Conversion ISR on CPU1 will read each
//! result and write it into a data register in the IPC. An IPC interrupt
//! will then be triggered on CPU2 which fetches this data and stores it in
//! a circular buffer. The same ISR grabs a data point from a sine table and
//! loads it into a different IPC register for transmission to CPU1. This
//! triggers an interrupt on CPU1 to fetch the sine data and write it into
//! DAC-B. The DAC-B output is connected by a jumper wire to the ADCINA0 pin.
//! If the program runs as expected the sine table and ADC results buffer on
//! CPU2 should contain very similar data.
//!
//! \b External \b Connections \n
//!  - Jumper cable between ADCINA0 pin to the DACB pin
//!
//! \b Watch \b Variables \n
//!  - None.
//!
//############################################################################
// $Copyright:
// Copyright (C) 2022 Texas Instruments Incorporated - http://www.ti.com
//
// Redistribution and use in source and binary forms, with or without
// modification, are permitted provided that the following conditions
// are met:
//
//   Redistributions of source code must retain the above copyright
//   notice, this list of conditions and the following disclaimer.
//
//   Redistributions in binary form must reproduce the above copyright
//   notice, this list of conditions and the following disclaimer in the
//   documentation and/or other materials provided with the
//   distribution.
//
//   Neither the name of Texas Instruments Incorporated nor the names of
//   its contributors may be used to endorse or promote products derived
//   from this software without specific prior written permission.
//
// THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
// "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
// LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
// A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
// OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
// SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
// LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
// DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
// THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
// (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
// OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
// $
//############################################################################

#include "driverlib.h"
#include "device.h"
#include "board.h"
// Included Files
#include "ipc.h"
#include "c2000ware_libraries.h"

// Globals
#define REALTIME
// Counter to slow down LED toggling in ipc1_ISR
uint16_t LedCtr1 = 0;        

// temporary time values
#ifndef REALTIME
float32_t time1 = 0.000001453240838;
float32_t time2 = 0.000001222076755;
float32_t time3 = 0.0000008341107465;
float32_t time4 = 0.000002189710442;
float32_t time5 = 0.000001359549651;
float32_t time6 = 0.000001204631383;
#endif

// one line sync
inline void sync_epwm() {
    EPWM_forceSyncPulse(myEPWM_intgen_BASE);
    EPWM_forceSyncPulse(myEPWM5_BASE);
    EPWM_forceSyncPulse(myEPWM1_BASE);
    EPWM_forceSyncPulse(myEPWM2_BASE);
    EPWM_forceSyncPulse(myEPWM3_BASE);
    EPWM_forceSyncPulse(myEPWM4_BASE);
}
inline void set_period_epwm(uint16_t period) {
    EPWM_setTimeBasePeriod(myEPWM_intgen_BASE, period);
    EPWM_setTimeBasePeriod(myEPWM5_BASE, period);
    EPWM_setTimeBasePeriod(myEPWM1_BASE, period);
    EPWM_setTimeBasePeriod(myEPWM2_BASE, period);
    EPWM_setTimeBasePeriod(myEPWM3_BASE, period);
    EPWM_setTimeBasePeriod(myEPWM4_BASE, period);
}

// Declaration of ISR functions
interrupt void adcA1ISR(void);
interrupt void ipc1_ISR(void);

interrupt void adcA1ISR(void)
{
    uint32_t adcResult;
    
    // Read the sample from the ADC
    adcResult = (uint32_t)ADC_readResult(ADCARESULT_BASE, ADC_SOC_NUMBER0);
    
    // Send it over to CPU2
    IPC_sendCommand(IPC_CPU1_L_CPU2_R, IPC_FLAG0, false, 0, 0,
                    adcResult);
    // Clear interrupt flags
    Interrupt_clearACKGroup(INTERRUPT_ACK_GROUP1);
    ADC_clearInterruptStatus(ADCA_BASE, ADC_INT_NUMBER1);
}

interrupt void ipc1_ISR(void) 
{
    uint32_t cmd, addr, datasin;
    float32_t * data = (float32_t *)0x03F800; // CPU 2 to CPU 1 message ram
    
    // Clear the interrupt flags
    Interrupt_clearACKGroup(INTERRUPT_ACK_GROUP1);
    
    // Get the next DAC sample from CPU2
    IPC_readCommand(IPC_CPU1_L_CPU2_R, IPC_FLAG1, false, &cmd, &addr, &datasin);
    
    // Acknowledge IPC1 flag from remote
    IPC_ackFlagRtoL(IPC_CPU1_L_CPU2_R, IPC_FLAG1);

    // Load the new sample on the DAC
    DAC_setShadowValue(DACB_BASE, (uint16_t)datasin);

    // setting ePWM modules to whatever
   
    uint16_t time_in_sysclocks[6];
    #ifndef REALTIME
    time_in_sysclocks[0] = (uint16_t)((float32_t)time1 * (float32_t)(DEVICE_SYSCLK_FREQ)); // time1 in sysclocks, etc
    time_in_sysclocks[1] = time_in_sysclocks[0] + (uint16_t)((float32_t)time2 * (float32_t)(DEVICE_SYSCLK_FREQ));
    time_in_sysclocks[2] = time_in_sysclocks[1] + (uint16_t)((float32_t)time3 * (float32_t)(DEVICE_SYSCLK_FREQ));
    time_in_sysclocks[3] = time_in_sysclocks[2] + (uint16_t)((float32_t)time4 * (float32_t)(DEVICE_SYSCLK_FREQ));
    time_in_sysclocks[4] = time_in_sysclocks[3] + (uint16_t)((float32_t)time5 * (float32_t)(DEVICE_SYSCLK_FREQ));
    time_in_sysclocks[5] = time_in_sysclocks[4] + (uint16_t)((float32_t)time6 * (float32_t)(DEVICE_SYSCLK_FREQ));
    #endif
    #ifdef REALTIME
    time_in_sysclocks[0] = (uint16_t)((float32_t)data[0] * (float32_t)(DEVICE_SYSCLK_FREQ)); // time1 in sysclocks, etc
    time_in_sysclocks[1] = time_in_sysclocks[0] + (uint16_t)((float32_t)data[1] * (float32_t)(DEVICE_SYSCLK_FREQ));
    time_in_sysclocks[2] = time_in_sysclocks[1] + (uint16_t)((float32_t)data[2] * (float32_t)(DEVICE_SYSCLK_FREQ));
    time_in_sysclocks[3] = time_in_sysclocks[2] + (uint16_t)((float32_t)data[3] * (float32_t)(DEVICE_SYSCLK_FREQ));
    time_in_sysclocks[4] = time_in_sysclocks[3] + (uint16_t)((float32_t)data[4] * (float32_t)(DEVICE_SYSCLK_FREQ));
    time_in_sysclocks[5] = time_in_sysclocks[4] + (uint16_t)((float32_t)data[5] * (float32_t)(DEVICE_SYSCLK_FREQ));
    #endif
    // set new period:
    set_period_epwm(time_in_sysclocks[5]);

    // epwm 1 is the first spike of channel 0: (time3 to time4) (pin 36)
    EPWM_setCounterCompareValue(myEPWM1_BASE, EPWM_COUNTER_COMPARE_A, (uint16_t)(time_in_sysclocks[2]-40)); // 40 sysclocks is 200ns
    EPWM_setCounterCompareValue(myEPWM1_BASE, EPWM_COUNTER_COMPARE_B, (uint16_t)(time_in_sysclocks[3]-90)); // 90 sysclocks is 450ns
    // epwm 5 is the second spike of channel 0: (time5 to time6) (pin 78)
    EPWM_setCounterCompareValue(myEPWM5_BASE, EPWM_COUNTER_COMPARE_A, (uint16_t)(time_in_sysclocks[4]-40)); // 40 sysclocks is 200ns
    EPWM_setCounterCompareValue(myEPWM5_BASE, EPWM_COUNTER_COMPARE_B, (uint16_t)(time_in_sysclocks[5]-90)); // 90 sysclocks is 450ns

    // epwm 2 is channel 1: (time1 to time2) (pin 80)
    EPWM_setCounterCompareValue(myEPWM2_BASE, EPWM_COUNTER_COMPARE_A, (uint16_t)(time_in_sysclocks[0]-42)); // 42 sysclocks is 210ns
    EPWM_setCounterCompareValue(myEPWM2_BASE, EPWM_COUNTER_COMPARE_B, (uint16_t)(time_in_sysclocks[1]-72)); // 90 sysclocks is 360ns
    
    // epwm 3 is channel 2: (time3 to time4) (pin 74)
    EPWM_setCounterCompareValue(myEPWM3_BASE, EPWM_COUNTER_COMPARE_A, (uint16_t)(time_in_sysclocks[2]-22)); // 22 sysclocks is 110ns
    EPWM_setCounterCompareValue(myEPWM3_BASE, EPWM_COUNTER_COMPARE_B, (uint16_t)(time_in_sysclocks[3]-32)); // 32 sysclocks is 160ns
    
    // epwm 4 is the first spike of channel 3: (time1 to time2) (pin 76)
    EPWM_setCounterCompareValue(myEPWM4_BASE, EPWM_COUNTER_COMPARE_A, (uint16_t)(time_in_sysclocks[0]-20)); // 20 sysclocks is 100ns
    EPWM_setCounterCompareValue(myEPWM4_BASE, EPWM_COUNTER_COMPARE_B, (uint16_t)(time_in_sysclocks[1]-28)); // 28 sysclocks is 140ns
    // epwm intgen is the second spike of channel 3: (time1 to time2) (pin 38) (this one also generates the ADC sampling interrupt)
    EPWM_setCounterCompareValue(myEPWM_intgen_BASE, EPWM_COUNTER_COMPARE_A, (uint16_t)(time_in_sysclocks[0]-20)); // 20 sysclocks is 100ns
    EPWM_setCounterCompareValue(myEPWM_intgen_BASE, EPWM_COUNTER_COMPARE_B, (uint16_t)(time_in_sysclocks[1]-28)); // 28 sysclocks is 140ns
    //sync_epwm();
    
    // Toggle LED1 at a rate of 1Hz
    if (LedCtr1++ >= 50000) {
        GPIO_togglePin(DEVICE_GPIO_PIN_LED1);
        LedCtr1 = 0;
    }
}



void main(void)
{
    // Initialize device clock and peripherals
    Device_init();

    // Disable pin locks and enable internal pull ups.
    Device_initGPIO();

    // Initialize PIE and clear PIE registers. Disables CPU interrupts.
    Interrupt_initModule();

    // Initialize the PIE vector table with pointers to the shell Interrupt
    // Service Routines (ISR).
    Interrupt_initVectorTable();

    // Initialize all of the required peripherals using SysConfig
    Board_init();
    //EPWM_setGlobalLoadTrigger(myEPWM5_BASE, EPWM_GL_LOAD_PULSE_SYNC_OR_CNTR_ZERO);
    //EPWM_setGlobalLoadTrigger(myEPWM_intgen_BASE, EPWM_GL_LOAD_PULSE_SYNC_OR_CNTR_ZERO);
    //EPWM_setGlobalLoadTrigger(myEPWM1_BASE, EPWM_GL_LOAD_PULSE_SYNC_OR_CNTR_ZERO);
    //EPWM_setTimeBasePeriod(EPWM_GL_REGISTER_TBPRD_TBPRDHR, 1199);
    set_period_epwm(1199);
    sync_epwm();

    // Short delay to let the DAC and other peripherals start up.
    DEVICE_DELAY_US(1000);
    
    // Clear any IPC flags if set already
    IPC_clearFlagLtoR(IPC_CPU1_L_CPU2_R, IPC_FLAG_ALL);
    
    // Synchronize both the cores.
    IPC_sync(IPC_CPU1_L_CPU2_R, IPC_FLAG17);

    // Enable Global Interrupt (INTM) and realtime interrupt (DBGM)
    EINT;
    ERTM;

    while (1) {NOP;};
}

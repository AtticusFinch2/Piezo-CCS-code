//############################################################################
//
// FILE: lab_main_cpu2.c
//
// TITLE: Lab - Empty SysConfig Inter Processor Communications
//
// C2K ACADEMY URL: https://dev.ti.com/tirex/explore/node?node=AOpze8ebskysmgASY3VKSA__jEBbtmC__LATEST
//
//! \addtogroup academy_lab_list
//! <h1> Lab Solution on Inter Processor Communication (CPU2)</h1>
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
#include "ipc.h"
#include "c2000ware_libraries.h"

// Bits of output for the DAC
#define DAC_OUTPUT_BITS 11 

// Buffer bits
#define BUF_BITS 8

// Buffer length
#define BUF_LEN (1 << BUF_BITS)   

// Buffer index mask
#define BUF_MASK ((uint16_t)(BUF_LEN - 1))  

// Sin table bits
#define LUT_BITS 6    

// Sin table length
#define LUT_LEN (1 << LUT_BITS)  

// Sin table index mask
#define LUT_MASK ((uint16_t)(LUT_LEN - 1))

// ADC buffer to store samples
uint16_t AdcBuf[BUF_LEN];     

// ADC buffer index
uint16_t AdcBufIdx = 0;  

// Sin table index, i.e., phase
uint16_t SinPhase = 0; 

// Counter to slow down the toggling of the LED
uint16_t LedCtr2 = 0;


//
// ########################## PIEZO STUFF STARTS HERE!!! ##########################
//
#define CLAMP_HIGH 0.05
#define CLAMP_LOW -0.05
struct complex_float {
    float32_t real;
    float32_t imaginary;
};
inline struct complex_float cmul(struct complex_float a1, struct complex_float a2) {
    struct complex_float ans;
    ans.real = (a1.real * a2.real)-(a1.imaginary * a2.imaginary);
    ans.imaginary = (a1.real * a2.imaginary)+(a1.imaginary * a2.real);
    return ans;
}
inline struct complex_float cadd(struct complex_float a1, struct complex_float a2) {
    struct complex_float ans;
    ans.real = a1.real+a2.real;
    ans.imaginary = a1.imaginary+ a2.imaginary;
    return ans;
}
inline struct complex_float csub(struct complex_float a1, struct complex_float a2) {
    struct complex_float ans;
    ans.real = a1.real-a2.real;
    ans.imaginary = a1.imaginary-a2.imaginary;
    return ans;
}
inline struct complex_float csmul(float32_t a1, struct complex_float a2) {
    struct complex_float ans;
    ans.real = a1 * a2.real;
    ans.imaginary = a1 * a2.imaginary;
    return ans;
}
inline struct complex_float csadd(float32_t a1, struct complex_float a2) {
    struct complex_float ans;
    ans.real = a1+a2.real;
    ans.imaginary = a2.imaginary;
    return ans;
}
float32_t realp(struct complex_float a1) {
    float32_t ans;
    ans = a1.real;
    return ans;
}
float32_t cmulrealp(struct complex_float a1, struct complex_float a2) {
    float32_t ans;
    ans = (a1.real * a2.real)-(a1.imaginary * a2.imaginary);
    return ans;
}

uint32_t count = 0;
float32_t time1;
float32_t time2;
float32_t time3;
float32_t time4;
float32_t time5;
float32_t time6;
float32_t qnb_global;

inline void calculate_times(float32_t Vn, float32_t Vdes) {
    //GPIO_togglePin(myGPIO0);
    // pre-baked stuff
    //{il0, vcs0, vcp0} = {0,  -4.22*10, 10}
    float32_t il0 = 0;
    float32_t vcs0 = -42.2;
    float32_t vcp0 = 10;
    //cs1 = 1.216*10^(-9)
    float32_t cs1 = 0.000000001216;
    //cp1 = 5.168*10^(-9) + .5*10^(-9)
    float32_t cp1 = 0.000000005168 + 0.0000000005;
    //l1 = .00158
    float32_t l1 = 0.00158;              //<- unused, inlined
    //ws1 = 1/Sqrt[l1*cs1]
    float32_t ws1 = 1/sqrtf(((float32_t)l1)*cs1);
    //wp1 = Sqrt[(cs1+ cp1)/(l1*cs1*cp1)]
    float32_t wp1 = sqrtf((float32_t)((cs1+cp1)/(((float32_t)l1)*cs1*cp1)));
    //cout = 10^(-6) (*effective, not just output capacitor*)
    //float32_t cout = 10^(-6);             //<- unused, inlined
    //cout02cs = cout/(2*cs1)
    float32_t mcout02cs = -(0.000001) / (2*cs1);
    //P[cp_, cs_, wp_, ws_] = -(1/2)-(cp (wp+ws))/(2 cs ws)
    //Q[cp_, cs_, wp_, ws_] = (cp wp-(cp+cs) ws)/(2 cs ws)
    //P1 = P[cp1, cs1, wp1, ws1] 
    //Q1 = Q[cp1, cs1, wp1, ws1] 
    float32_t P1 = -(0.5)-(cp1*(wp1+ws1))/(2*cs1*ws1);
    float32_t Q1 = (cp1*wp1-(cp1+cs1)*ws1)/(2*cs1*ws1);
    //P1pQ1 = P1 + Q1
    float32_t P1pQ1 = P1+Q1;
    //P1mQ1 = P1 - Q1
    float32_t P1mQ1 = P1-Q1;
    //mP1PQ1r = -(1/(P1+Q1))
    float32_t mP1PQ1r = -(1/(P1+Q1));
    //P1PQ1r = 1/(P1+Q1)
    float32_t P1PQ1r = -mP1PQ1r;
    //P1mQ1r = 1/(P1-Q1)
    float32_t P1mQ1r = 1/(P1-Q1);
    //P1smQ1sr = 1/(P1^2-Q1^2)
    float32_t P1smQ1sr = 1/((P1*P1)-(Q1*Q1));
    //P1dP1smQ1s = P1/(P1^2-Q1^2)
    float32_t P1dP1smQ1s = P1 * P1smQ1sr;

    //mQ1dP1smQ1s = -Q1/(P1^2-Q1^2)
    float32_t mQ1dP1smQ1s = -Q1 * P1smQ1sr;
    //P14od = P1^4/(P1^2-Q1^2)^2
    float32_t P14od = P1dP1smQ1s * P1dP1smQ1s * P1 * P1;
    //P13Q1od = (P1^3*Q1)/(P1^2-Q1^2)^2
    float32_t P13Q1od = P1dP1smQ1s * P1dP1smQ1s * Q1 * P1;
    //P12Q12od = (P1^2 Q1^2)/(P1^2-Q1^2)^2
    float32_t P12Q12od = P1dP1smQ1s * P1dP1smQ1s * Q1 * Q1;
    //P1Q13od = (P1 Q1^3)/(P1^2-Q1^2)^2
    float32_t P1Q13od = P1dP1smQ1s * P1smQ1sr * Q1 * Q1 * Q1;
    //Q14od = Q1^4/(P1^2-Q1^2)^2
    float32_t Q14od = mQ1dP1smQ1s * mQ1dP1smQ1s * Q1 * Q1;

    //P13od = P1^3/(P1^2-Q1^2)^2
    float32_t P13od = P1dP1smQ1s * P1dP1smQ1s * P1;
    //P12Q1od = (P1^2 Q1)/(P1^2-Q1^2)^2
    float32_t P12Q1od = P1dP1smQ1s * P1dP1smQ1s * Q1;
    //P1Q12od = (P1 Q1^2)/(P1^2-Q1^2)^2
    float32_t P1Q12od = P1dP1smQ1s * P1smQ1sr * Q1 * Q1;
    //Q13od = Q1^3/(P1^2-Q1^2)^2
    float32_t Q13od = mQ1dP1smQ1s * mQ1dP1smQ1s * Q1;
    //P1tQ1t4oP1pQ1 = (4 P1 Q1)/(P1 + Q1) (*always should be -1*)
    float32_t P1tQ1t4oP1pQ1 = -1;
    //P1tQ1 = P1 Q1
    float32_t P1tQ1 = P1*Q1;

    //1/(P1+Q1)
    //(mQ1dP1smQ1s+P1dP1smQ1s)
    //-1/(P1-Q1)
    //(mQ1dP1smQ1s-P1dP1smQ1s)
    //Z[r_, cs_, ws_] = (r+I cs ws)/(r-I cs ws)
    //z1 = Z[0.0000/(vcs0-vcp0), cs1, ws1]
    //U = {{0, I cp1 wp1, -I cp1 wp1}, {1, -cp1/cs1, -cp1/cs1}, {1, 1, 1}}
    //V = {{0, -I cs1 ws1, I cs1 ws1}, {1, 1, 1}, {1, 0, 0}}
    //{s0, t0, u0} = Inverse[U] . {il0, vcs0, vcp0}
    //u0t2r = 1/(2 u0)
    float32_t pi = 3.141592654;
    float32_t Pi = pi;
    float32_t s0 = (vcp0*cp1+vcs0*cs1)/(cp1+cs1);
    float32_t u0 = (vcp0- vcs0)*cs1/(2*(cp1+cs1));
    float32_t u0t2r = 1/(2*u0); // IMPORTANT!!! <- THIS IS WRONG, Will need the inverse of U directly
    //ws1r = 1/ws1
    float32_t ws1r = 1/ws1;
    //fs1r = 2*Pi*ws1r
    float32_t fs1r = 2 * pi * ws1r;
    //wp1r = 1/wp1
    float32_t wp1r = 1/wp1;
    //fp1r = 2*Pi*wp1r
    float32_t fp1r = 2 * pi * wp1r;
    //pi = Pi
    //pi2 = 2 Pi
    float32_t pi2 = 2 * pi;
    float32_t pi2r = 1/pi2;


    // reg3 = Vdes - Vn (*Real Vinc*)
    float32_t reg3 = Vdes - Vn;
    if (reg3 > CLAMP_HIGH) { // clamp it
        reg3 = CLAMP_HIGH;
    } else if (reg3 < CLAMP_LOW) {
        reg3 = CLAMP_LOW;
    }
    // (*branch based on if positive or negative*)
    // qnb = If[reg3>0, -1, 1]
    
    float32_t qnb = (reg3>0) ? -1 : 1;
    qnb_global = qnb;
    //float32_t qnb_greater_than_zero = (reg3>0) ? (float32_t)0xFFFFFFFF : (float32_t)0x00000000;

    // mp5tVn = -.5*Vn (*Real Predicted Voltage-.5. Goes to Memory*)
    float32_t mp5tVn = -0.5 * Vn;
    // reg1 = (Vn-s0)*u0t2r (*Real cs1*)
    float32_t reg1 = (Vn-s0)*u0t2r;
    // reg0 = Sqrt[1-reg1*reg1]*qnb (*Real sn1*)
    float32_t reg0 = sqrtf((1-(reg1*reg1)))*qnb;
    // reg2 = P1pQ1*reg1*u0 (*Real (P+Q)*u0*cs1*)
    float32_t reg2 = P1pQ1 * reg1 * u0;
    // reg3 = -qnb*reg3*cout02cs + reg2 (*Real vect2ar*)
    reg3 = qnb*reg3*mcout02cs + reg2;
    // reg4 = reg2*reg2 (*Real t1r*t1r*)
    float32_t reg4 = reg2*reg2;
    // reg5 = reg3*reg3 (*real vect2ar2*)
    float32_t reg5 = reg3*reg3;
    // time1 = fp1r*If[qnb>0, Mod[Arg[reg1 + reg0 * I]/2/Pi, 1], 1-Mod[Arg[reg1 + reg0 * I]/2/Pi, 1]]
    float32_t temp_tan = atan2f(reg0, -reg1);
    time1 = wp1r*(pi-temp_tan*qnb);
    //time1 = fp1r * (temp_tan + (qnb_less_than_or_equal_to_zero & (1 - (2 * temp_tan))));
    // ph1c = reg1 - reg0*I (*imaginary, Goes to Memory*)
    struct complex_float ph1c;
    ph1c.real = reg1;
    ph1c.imaginary = -1 * reg0;
    // reg1 = reg1 + reg0*I (*imaginary, Goes to Memory*)
    struct complex_float reg1c;
    reg1c.real = reg1;
    reg1c.imaginary = reg0;
    // ph1 = reg1 (*imaginary, storing in memory*)
    struct complex_float ph1 = reg1c;
    // reg0 = P1mQ1*u0*reg0 (*u1i*)
    reg0 = P1mQ1*u0*reg0;
    // ph12 = reg1*reg1 (*imaginary cmplx multiply, goes to memory*)
    struct complex_float ph12;
    ph12 = cmul(reg1c, reg1c);
    // reg1 = reg1-1 (*ph1 - 1, cmplx add*)
    reg1c.real -= 1;
    // ph1m1 = reg1 (*imaginary, storing in memory*)
    float32_t ph1m1real = reg1c.real;
    struct complex_float ph1m1 = reg1c;
    // reg1 = reg4 + reg0*reg0 (*real, ab2u2*)
    reg1 = reg4 + reg0*reg0;
    // tuang1 = reg2 + reg0*I (*imaginary, goes to memory*)
    struct complex_float tuang1;
    tuang1.real = reg2;
    tuang1.imaginary = reg0;
    // reg3 = reg3/reg1 (*vect2arnorm*)
    reg3 = reg3/reg1;
    // reg1 = Sqrt[reg1/reg5 - 1] (*root2*)
    reg1 = sqrtf((reg1/reg5) - 1);
    // reg2 = reg2*reg3 (*realtreal2*)
    reg2 = reg2*reg3;
    // reg0 = reg0*reg3 (*realtim2*)
    reg0 = reg0*reg3;
    // reg4 = -reg0 (*-realtim2*)
    reg4 = -reg0;
    // reg0 = reg1*reg0 (*root2trti*)
    reg0 = reg1*reg0;
    // reg1 = reg1*reg2 (*root2trtr*)
    reg1 = reg1*reg2;
    // reg5 = reg4+ reg1 (*sn21*)
    reg5 = reg4+ reg1;
    // reg3 = reg2 - reg0 (*cs22*)
    reg3 = reg2 - reg0;
    // reg0 = reg2 + reg0 (*cs21*)
    reg0 = reg2 + reg0;
    // reg1 = reg4 - reg1 (*sn22*)
    reg1 = reg4 - reg1;
    // reg2 = If[Xor[(reg5>0), qnb>0]==Xor[(reg1>0) , qnb>0],Xor[(reg0<reg1),Xor[(reg5>0),  (qnb>0)]],Xor [(reg5>0), ( qnb>0)]]  
    //          (*choice2=If[Xor[(sn21>0), qnb>0]==Xor[(sn22>0) , qnb>0],Xor[(cs21<cs22),Xor[(sn21>0),  (qnb>0)]],Xor [(sn21>0), ( qnb>0)]]*)      
    //             (*bool, choice2, not sure how to most efficiently do this.*)
    bool reg2b = ((reg5>0) == (reg1>0)) ? (reg0<reg1)^((reg5>0)^(qnb>0)) : ((reg5>0)^(qnb>0)); // did a k-map to simplify, compiler will make much better
    // reg1 = If[reg2, reg1, reg5] (*sn2*)
    reg1 = reg2b ? reg1 : reg5;
    // reg0 = If[reg2, reg3, reg0] (*cs2*)
    reg0 = reg2b ? reg3 : reg0;
    // time2 = fs1r*If[qnb>0, Mod[Arg[reg0 + reg1 * I]/2/Pi, 1], 1-Mod[Arg[reg0 + reg1 * I]/2/Pi, 1]] (*to memory*)
    temp_tan = atan2f(reg1, -reg0);
    time2 = ws1r*(pi-temp_tan*qnb);
    //time2 = fs1r * (temp_tan + (float32_t)(qnb_less_than_or_equal_to_zero & (1 - (2 * temp_tan))));
    // reg5  = reg0 - I*reg1 (*imaginary ph2c*)
    struct complex_float reg5c;
    reg5c.real = reg0;
    reg5c.imaginary = -1 * reg1;
    // reg0 = reg0 + I*reg1 (*ph2, send to memory*)
    struct complex_float reg0c;
    reg0c.real = reg0;
    reg0c.imaginary = reg1;
    // ph2 = reg0 (*imaginary, sending to memory*)
    struct complex_float ph2 = reg0c;
    // reg2 = ph1*reg0 (*imaginary ph1ph2, send to memory*)
    struct complex_float reg2c;
    reg2c = cmul(ph1, reg0c);
    // ph1ph2 = reg2 (*imaginary, sending to memory*)
    struct complex_float ph1ph2 = reg2c;
    // reg3 = reg0*reg0 (*imaginary, ph22, send to memory*)
    struct complex_float reg3c;
    reg3c = cmul(reg0c, reg0c);
    // ph22 = reg3 (*imaginary, sending to memory*)
    struct complex_float ph22 = reg3c;
    // ph1tph2c = ph1*reg5  (*imaginary, sending to memory*)
    struct complex_float ph1tph2c;
    ph1tph2c = cmul(ph1, reg5c);
    // ph2pph1m1 = reg0 + ph1m1 (*imaginary, ph2pph1m1, send to memory*)
    struct complex_float ph2pph1m1;
    ph2pph1m1.real = reg0c.real + ph1m1.real;
    ph2pph1m1.imaginary = reg0c.imaginary + ph1m1.imaginary;
    // ph2tph1m1 = reg0*ph1m1 (*sending to memory*)
    struct complex_float ph2tph1m1;
    ph2tph1m1 = cmul(reg0c, ph1m1);
    // reg0 = reg0*tuang1 (*tu12 = ph2*tuang1*)
    reg0c = cmul(reg0c, tuang1);
    // reg4 = Re[reg0]*P1PQ1r (*Real t2r*)
    reg4 = reg0c.real * P1PQ1r;
    // reg0 = Im[reg0]*P1mQ1r (*real u2i*)
    reg0 = reg0c.imaginary * P1mQ1r;
    // reg2 = Conjugate[reg2] (*ph1cph2c, send to memory*)
    reg2c.imaginary = -1 * reg2c.imaginary;
    // ph1cph2c = reg2 (*imaginary, sending to memory*)
    struct complex_float ph1cph2c = reg2c;
    // reg1 = reg3-1 (*imaginary, ph22m1, send to memory*)
    reg1c = reg3c;
    reg1c.real -= 1;
    // ph22m1 = reg1 (*imaginary, sending to memory*)
    struct complex_float ph22m1 = reg1c;
    // ph12ph22 = reg3*ph12 (*imaginary, send to memory*)
    struct complex_float ph12ph22;
    ph12ph22 = cmul(reg3c, ph12);
    // PQ2Dph1cph2c = reg2*P1Q12od (*imaginary, send to memory*)
    struct complex_float PQ2Dph1cph2c;
    PQ2Dph1cph2c.imaginary = reg2c.imaginary * P1Q12od;
    PQ2Dph1cph2c.real = reg2c.real * P1Q12od;
    // ph22m1tph12 = reg1*ph12 (*imaginary, send to memory*)
    struct complex_float ph22m1tph12;
    ph22m1tph12 = cmul(reg1c, ph12);
    // ph22m1pph12 = reg1+ph12 (*imaginary, send to memory*)
    struct complex_float ph22m1pph12;
    ph22m1pph12.real = reg1c.real + ph12.real;
    ph22m1pph12.imaginary = reg1c.imaginary + ph12.imaginary;
    // reg2 = mp5tVn+ reg4 (*real, vect3ar*)
    reg2 = mp5tVn + reg4;
    // reg3 = reg0*reg0 (*real, u2i*u2i*)
    reg3 = reg0*reg0;
    // reg1 = reg3  + reg4*reg4(*real, ab2u3*)
    reg1 = reg3 + reg4*reg4;
    // reg5 = reg2*reg2 (*real, vect3ar2*)
    reg5 = reg2*reg2;
    // reg2 = reg2/reg1 (*vect3arnorm*)
    reg2 = reg2/reg1;
    // reg1 = Sqrt[reg1/reg5-1] (*root3*)
    reg1 = sqrtf(reg1/reg5 - 1);
    // reg4 = reg4*reg2 (*realtreal3*)
    reg4 = reg4*reg2;
    // reg0 = reg0*reg2 (*realtim3*)
    reg0 = reg0*reg2;
    // reg2 = -reg0 (*-realtim3*)
    reg2 = -1 * reg0;
    // reg0 = reg0*reg1 (*root3trti*)
    reg0 = reg0*reg1;
    // reg1 = reg4*reg1 (*root3trtr*)
    reg1 = reg4*reg1;
    // reg3 = reg2 + reg1 (*sn31*)
    reg3 = reg2+reg1;
    // reg1 = reg2 - reg1 (*sn32*)
    reg1 = reg2 - reg1;
    // reg5 = reg0 + reg4 (*cs31*)
    reg5 = reg0 + reg4;
    // reg0 = reg4 - reg0 (*csr32*)
    reg0 = reg4 - reg0;
    // reg2=If[Xor[(reg3>0), qnb>0]==Xor[(reg1>0) , qnb>0],Xor[(reg5<reg0),Xor[(reg3>0),  (qnb>0)]],Xor [(reg3>0), ( qnb>0)]] (*bool choice3*)
    reg2b = ((reg3>0) == (reg1>0)) ? (reg5<reg0)^((reg3>0)^(qnb>0)) : ((reg3>0)^(qnb>0));
    // reg1 = If[reg2, reg1, reg3] (*sn3*)
    reg1 = reg2b ? reg1 : reg3;
    // reg0 = If[reg2, reg0, reg5] (*cs3*)
    reg0 = reg2b ? reg0 : reg5;
    // time3 = fp1r*If[qnb>0, Mod[Arg[reg0 + reg1* I]/2/Pi, 1], 1-Mod[Arg[reg0 + reg1 * I]/2/Pi, 1]]  (*to memory*)
    temp_tan = atan2f(reg1, -reg0);
    time3 = wp1r*(pi-temp_tan*qnb);
    //time3 = fp1r * (temp_tan + (qnb_less_than_or_equal_to_zero & (1 - (2 * temp_tan))));
    // reg2 = reg0 - reg1*I (*imaginary, ph3c*)
    reg2c.real = reg0;
    reg2c.imaginary =  -1 * reg1;
    // ph3c = reg2 (*imaginary*)
    struct complex_float ph3c = reg2c;
    // reg1 = reg0 + reg1*I (*imaginary, ph3*)
    reg1c.real = reg0;
    reg1c.imaginary = reg1;
    // ph3 = reg1 (*imaginary*)
    struct complex_float ph3 = reg1c;
    // ph32 = reg1*reg1 (*imaginary*)
    struct complex_float ph32;
    ph32 = cmul(reg1c, reg1c);
    // ph1cph2cph3c = reg2*ph1cph2c (*imaginary*)
    struct complex_float ph1cph2cph3c;
    ph1cph2cph3c = cmul(reg2c, ph1cph2c);
    // ph3m1 = reg1-1 (*imaginary*)
    struct complex_float ph3m1 = reg1c;
    ph3m1.real -= 1;

    // reg2 = ph1cph2cph3c*(P14od + P12Q12od*((ph32+ph12)*ph22m1 - (ph22+ph12ph22*ph32)))+Q14od*ph1tph2c*ph3  (*imaginary, m3, save to memory*)
    // here we go... This is m3
    
    reg2c = cadd(cmul(ph1cph2cph3c, csadd(P14od, csmul(P12Q12od, csub(cmul(ph22m1, cadd(ph32, ph12)), cadd(ph22, cmul(ph12ph22, ph32)))))), csmul(Q14od, cmul(ph1tph2c, ph3)) );
    //test1 = reg2c.real;
    //test2 = reg2c.imaginary;
    struct complex_float m3 = reg2c;
    // reg0 = Re[P13od*(ph1m1 + ph1ph2*ph3m1) + P12Q1od*ph1cph2cph3c*(ph3m1+ph2tph1m1*ph3+ph22m1tph12*ph3m1) + P1Q12od*ph1cph2c*(ph1ph2 - ph22m1*ph3m1 - ph12*(ph2+ph3m1)) + Q13od*ph1c*ph3c*(ph2 - ph3*(ph2pph1m1))] (*real, real part of k3, save to memory*)
    // mama mia, here we go again, this gives us k3

    // Term 1: P13od*(ph1m1 + ph1ph2*ph3m1)
    // Real part: P13o2*(ph1m1.real + real (ph1ph2*ph3m1))
    // t3     = ph1ph2 * ph3m1;
    float32_t temp1 = P13od* (ph1m1real+ cmulrealp(ph1ph2, ph3m1));
    //test3 = temp1;
    // Term 2: P12Q1od*ph1cph2cph3c*(ph3m1 + ph2tph1m1*ph3 + ph22m1tph12*ph3m1)        
    float32_t temp2 = P12Q1od*cmulrealp(ph1cph2cph3c, cadd(cadd(ph3m1,cmul(ph2tph1m1, ph3)), cmul(ph22m1tph12, ph3m1)));
    //test4 = temp2;
    // Term 3: P1Q12od*ph1cph2c*(ph1ph2 - ph22m1*ph3m1 - ph12*(ph2+ph3m1))
    float32_t temp3 = P1Q12od*cmulrealp(ph1cph2c, csub(ph1ph2, cadd(cmul(ph22m1, ph3m1), cmul(ph12, cadd(ph2, ph3m1)))));
    //test5 = temp3;
    
    // Term 4: Q13od*ph1c*ph3c*(ph2 - ph3*(ph2pph1m1))
    float32_t temp4 = Q13od*cmulrealp(ph1c, cmul(ph3c, csub(ph2, cmul(ph3, ph2pph1m1)))); 
    //test6 = temp4;
    // reg0=result
    reg0 = temp1+temp2+temp3+temp4;
    //test7 = reg0;
    // rek3 = reg0 (*save to memory*)
    float32_t rek3 = reg0;
    // reg1 = ph1cph2cph3c*(P1Q13od*(ph22 - ph22m1pph12*ph32) + P13Q1od*(ph12*(ph22*ph32-ph22m1)-1)) (*imaginary, n3*)
    // t2 = P13Q1od*(ph12*(ph22*ph32-ph22m1)-1)
    struct complex_float t2 = cmul(ph12, csub(cmul(ph22, ph32), ph22m1));
    t2.real -= 1;
    t2 = csmul(P13Q1od, t2);
    reg1c = cmul(ph1cph2cph3c, cadd(csmul(P1Q13od, csub(ph22, cmul(ph22m1pph12, ph32))), t2));
    // reg3 =P1tQ1*reg2 (*imaginary, P*Q*m3*)
    reg3c = csmul(P1tQ1, reg2c);
    //test8 = reg1c.real;
    //test9 = reg1c.imaginary;
    // reg4 = Conjugate[reg1] (*imaginary, o3, save to memory*)
    struct complex_float reg4c;
    reg4c.real = reg1c.real;
    reg4c.imaginary = -1 * reg1c.imaginary;
    // o3 = reg4 (*imaginary, saving to memory*)
    struct complex_float o3 = reg4c;
    // reg2 = reg2 + reg1 (*imaginary, m3 + n3*)
    reg2c = cadd(reg2c, reg1c);
    // reg4 = reg4*reg2 (*imaginary, m3pn3*o3*)
    reg4c = cmul(reg4c, reg2c);
    // reg0 = -2*reg0 (* -j3pk3*)
    reg0 = -2 * reg0;
    // reg2 = reg2*reg4 + reg1  (* n3 + m3pn32o*)
    reg2c = cadd(cmul(reg2c, reg4c), reg1c);
    // reg4 = reg4 + 1 (*m3pn3o+1*)
    reg4c.real += 1;
    // reg5 = reg0*reg0 (*real, j3pk3*j3pk3*)
    reg5 = reg0*reg0;
    // reg0 = reg0*reg4 (*imaginary, denom4b*)
    reg0c = csmul(reg0, reg4c);
    // reg3 = reg3*reg5 (*P*Q*j3pk3*j3pk3*m3*)
    reg3c = csmul(reg5, reg3c);
    // reg2 = reg2+reg3 (*num4b*)
    reg2c = cadd(reg2c, reg3c);
    // reg1 = Conjugate[reg2] (*imaginary, num4bc*)
    reg1c.real = reg2c.real;
    reg1c.imaginary = -1 * reg2c.imaginary;
    // reg0 = reg0*reg1 (*denom4*)
    reg0c = cmul(reg0c, reg1c);
    // reg2 = Re[reg2*reg1] (*real, num4*)
    reg2 = cmul(reg2c, reg1c).real;
    // reg1 = Im[reg0] (*real, denom4i*)
    reg1 = reg0c.imaginary;
    // reg0 = Re[reg0] (*real, denom4r*)
    reg0 = reg0c.real;
    // reg4 = reg1*reg1 (*real, denom4i*denom4i*)
    reg4 = reg1 * reg1;
    // reg3 = reg0*reg0+reg4 (*abdenom42*)
    reg3 = reg0*reg0 + reg4;
    // reg5 = reg2*reg2 (*real, vect4ar2*)
    reg5 = reg2*reg2;
    // reg2 = reg2/reg3 (*num4norm*)
    reg2 = reg2/reg3;
    // reg3 = Sqrt[reg3/reg5-1] (*root4*)
    reg3 = sqrtf(reg3/reg5 -1);
    // reg0 = reg0*reg2 (*realtreal4*)
    reg0 = reg0*reg2;
    // reg2 = reg2*reg1 (*realtim4*)
    reg2 = reg2*reg1;
    // reg4 = -reg2 (*-realtim4*)
    reg4 = -1 * reg2;
    // reg2 = reg2*reg3 (*root4trti*)
    reg2 = reg2*reg3;
    // reg3 = reg0*reg3 (*root4trtr*)
    reg3 = reg0*reg3;
    // reg5 = reg4 + reg3 (*real, sn41*)
    reg5 = reg4+reg3;
    // reg3 = reg4 - reg3 (*sn42*)
    reg3 = reg4 - reg3;
    // reg1 = reg2 + reg0 (*real, cs41*)
    reg1 = reg2 + reg0;
    // reg0 = reg0 - reg2 (*cs42*)
    reg0 = reg0-reg2;
    // reg2=If[Xor[(reg5>0), qnb>0]==Xor[(reg3>0) , qnb>0],Xor[(reg1<reg0),Xor[(reg5>0),  (qnb>0)]],Xor [(reg5>0), ( qnb>0)]] (*bool choice4*)
    reg2b = ((reg5>0) == (reg3>0)) ? (reg1<reg0)^((reg5>0)^(qnb>0)) : ((reg5>0)^(qnb>0));
    // reg3 = If[reg2, reg3, reg5] (*sn4*)
    reg3 = reg2b ? reg3 : reg5;
    // reg0 = If[reg2, reg0, reg1] (*cs4*)
    reg0 = reg2b ? reg0 : reg1;
    // time4 = fs1r*If[qnb>0, Mod[Arg[reg0 + reg3* I]/2/Pi, 1], 1-Mod[Arg[reg0 + reg3 * I]/2/Pi, 1]]  (*to memory*)
    temp_tan = atan2f(reg3, -reg0);
    time4 =  ws1r*(pi-temp_tan*qnb);
    // reg1 = (reg0 - I*reg3)*m3 (*imaginary, m3n*)
    reg1c.real = reg0;
    reg1c.imaginary = -1 * reg3;
    reg1c = cmul(reg1c, m3);
    // reg0 = (reg0+I*reg3)*o3 (*imaginary, o3n*)
    reg0c.real = reg0;
    reg0c.imaginary = reg3;
    reg0c = cmul(reg0c, o3);
    // reg5 = reg0 + reg1 (*imaginary, m3n + o3n*)
    reg5c = cadd(reg0c, reg1c);
    // reg2 = P1dP1smQ1s*reg1 (*P/(P^2-Q^2)*m3n*)
    reg2c = csmul(P1dP1smQ1s, reg1c);
    // reg4  =  P1dP1smQ1s *reg0 (*P/(P^2 - Q^2)*o3n*)
    reg4c = csmul(P1dP1smQ1s, reg0c);
    // reg3 = mQ1dP1smQ1s*reg1 + reg4 (*imaginary, o4*)
    reg3c = cadd(reg4c, csmul(mQ1dP1smQ1s, reg1c));

    // reg0 = mQ1dP1smQ1s*reg0+reg2  (*m4*)
    reg0c = cadd(reg2c, csmul(mQ1dP1smQ1s, reg0c));

    // reg1 = P1PQ1r*Re[reg5] - rek3 (*-re(k4)*)
    reg1 = P1PQ1r*reg5c.real - rek3;

    // reg2 = Conjugate[reg3] + reg0(*imaginary, n4, save to memory*)
    reg2c.real = reg3c.real;
    reg2c.imaginary = -1 * reg3c.imaginary;
    reg2c = cadd(reg2c, reg0c);
    // m4pn4 = reg2 (*saving to memory*)
    struct complex_float m4pn4 = reg2c;
    // reg0 = reg1*reg0 (*num5b*)
    reg0c = csmul(reg1, reg0c);
    // reg3 = reg2*reg3+P1smQ1sr (*denom5b*)
    reg3c = cmul(reg2c, reg3c);
    reg3c.real += P1smQ1sr;
    // reg1 = Conjugate[reg0] (*imaginary, num5bc*
    reg1c.real = reg0c.real;
    reg1c.imaginary = -1 * reg0c.imaginary;
    // reg3 = reg3*reg1 (*denom5*)
    reg3c = cmul(reg3c, reg1c);

    // reg0 = Re[reg0*reg1] (*real, num5*)
    reg0 = cmulrealp(reg0c, reg1c);

    // reg2 = Re[reg3] (*real, denom5r*)
    reg2 = reg3c.real;
    // reg3 = Im[reg3] (*real, denom5i*)
    reg3 = reg3c.imaginary;
    // reg4 = reg3*reg3(*real, denom5i*denom5i*)
    reg4 = reg3*reg3;
    // reg1 = reg2*reg2+reg4 (*abdenom52*)
    reg1 = reg2*reg2+reg4;
    // reg5 = reg0*reg0 (*rect5ar2*)
    reg5 = reg0 * reg0;
    // reg0 = reg0/reg1 (*num5norm*)
    reg0 = reg0/reg1;
    // reg1 = Sqrt[reg1/reg5 - 1] (*root5*)
    reg1 = sqrtf(reg1/reg5 - 1);
    // reg2 = reg2*reg0 (*realtreal5*)
    reg2 = reg2*reg0;
    // reg0 = reg3*reg0 (*realtim5*)
    reg0 = reg3*reg0;
    // reg5 = -reg0 (*-realtim5*)
    reg5 = -1 * reg0;
    // reg0 = reg0*reg1 (*root5trti*)
    reg0 = reg0*reg1;
    // reg1 = reg1*reg2 (*root5trtr*)
    reg1 = reg1*reg2;
    // reg4 = reg5 +reg1 (*sn51*)
    reg4 = reg5 +reg1;
    // reg1 = reg5 - reg1 (*sn52*)
    reg1 = reg5 - reg1;
    // reg3 = reg0 + reg2 (*cs51*)
    reg3 = reg0 + reg2;
    // reg0 = reg2 - reg0 (*cs52*)
    reg0 = reg2 - reg0;
    // reg2=If[Xor[(reg4>0), qnb>0]==Xor[(reg1>0) , qnb>0],Xor[(reg3<reg0),Xor[(reg4>0),  (qnb>0)]],Xor [(reg4>0), ( qnb>0)]] (*bool, choice5*)
    reg2b = ((reg4>0) == (reg1>0)) ? (reg3<reg0)^((reg4>0)^(qnb>0)) : ((reg4>0)^(qnb>0));
    // reg1 = If[reg2, reg1, reg4] (*sn5*)
    reg1 = reg2b ? reg1 : reg4;
    // reg0 = If[reg2, reg0, reg3] (*cs5*)
    reg0 = reg2b ? reg0 : reg3;
    //test1 = reg1;
    //test2 = reg0;
    // time5 = fp1r*If[qnb>0, Mod[Arg[reg0 + reg1* I]/2/Pi, 1], 1-Mod[Arg[reg0 + reg1* I]/2/Pi, 1]]  (*to memory*)
    temp_tan = atan2f(reg1, -reg0);
    time5 = wp1r*(pi-temp_tan*qnb);
    //time5 = fp1r * (temp_tan + (qnb_less_than_or_equal_to_zero & ()(1 - (2 * temp_tan))));
    // reg0 = m4pn4*(reg0 -  reg1*I) (*(m4+n4)*ph5c*)
    reg0c.real = reg0;
    reg0c.imaginary = -1 * reg1;
    reg0c = cmul(m4pn4, reg0c);
    // reg1 = P1pQ1*Re[reg0] (*real, cs6*)
    reg1 = P1pQ1 * reg0c.real;
    // reg0 = P1mQ1*Im[reg0] (*real, sn6*)
    reg0 = P1mQ1 * reg0c.imaginary;
    // time6 = fs1r*If[qnb>0, Mod[Arg[reg1 + reg0* I]/2/Pi, 1], 1-Mod[Arg[reg1 + reg0* I]/2/Pi, 1]]  (*to memory*)
    temp_tan = atan2f(reg0, -reg1);
    time6 = ws1r*(pi-temp_tan*qnb);
    //time6 = fs1r * temp_tan + (qnb_less_than_or_equal_to_zero & (1 - (2 * temp_tan)));


    //printf("times 1-6: %f, %f, %f, %f, %f, %f", time1, time2, time3, time4, time5, time6);
    //uint32_t timespent = CPUTimer_getTimerCount(CPUTIMER1_BASE);
    if (time1 != time2 && time3 != time4 && time5 != time6) {
        //GPIO_togglePin(myGPIO0);
        count++;
        //if (timespent == 0) {break;}
        if (count > 100000) {
            count = 0;
            GPIO_togglePin(DEVICE_GPIO_PIN_LED2);
        }
    }
}

//
// ########################## PIEZO STUFF ENDS HERE!!! ##########################
//

uint16_t SinTable[LUT_LEN] = {
    0x8000,0x8c8b,0x98f8,0xa527,0xb0fb,0xbc56,0xc71c,0xd133,
    0xda82,0xe2f1,0xea6d,0xf0e2,0xf641,0xfa7c,0xfd89,0xff61,
    0xffff,0xff61,0xfd89,0xfa7c,0xf641,0xf0e2,0xea6d,0xe2f1,
    0xda82,0xd133,0xc71c,0xbc56,0xb0fb,0xa527,0x98f8,0x8c8b,
    0x8000,0x7374,0x6707,0x5ad8,0x4f04,0x43a9,0x38e3,0x2ecc,
    0x257d,0x1d0e,0x1592,0x0f1d,0x09be,0x0583,0x0276,0x009e,
    0x0000,0x009e,0x0276,0x0583,0x09be,0x0f1d,0x1592,0x1d0e,
    0x257d,0x2ecc,0x38e3,0x43a9,0x4f04,0x5ad8,0x6707,0x7374,
};
interrupt void ipc0_ISR(void) //{return;}
{
    //GPIO_togglePin(myGPIO1);
    //GPIO_togglePin(myGPIO0);
    uint32_t cmd, addr;
    uint32_t data;
    
    // Clear interrupt flags.
    Interrupt_clearACKGroup(INTERRUPT_ACK_GROUP1);
    
    // Read the data from the IPC registers.
    IPC_readCommand(IPC_CPU2_L_CPU1_R, IPC_FLAG0, false, &cmd, &addr, &data);
    
    // Acknowledge IPC1 flag from remote.
    IPC_ackFlagRtoL(IPC_CPU2_L_CPU1_R, IPC_FLAG0);
    volatile float32_t Vin = ((((float32_t)data)/32761)-1) * -3.24 * 0.03 - 0.05;
    // Get the ADC sample from CPU1 and store it in a circular buffer.
    AdcBufIdx += 1;
    AdcBuf[AdcBufIdx & BUF_MASK] = (uint16_t)(data);
    
    //volatile float32_t Vn = 4.5;
    calculate_times(0, Vin);
    float32_t * times = (float32_t *)0x03F800; // CPU 2 to CPU 1 message address
    if (qnb_global == 1) {
        times[0] = time1;
        times[1] = time2;
        times[2] = time3;
        times[3] = time4;
        times[4] = time5;
        times[5] = time6;
    } else { // you can change things here
        times[5] = time1;
        times[4] = time2;
        times[3] = time3;
        times[2] = time4;
        times[1] = time5;
        times[0] = time6;
    }
    times[6] = qnb_global;
    
    
    
    
    // Send next DAC sample from the sinusoidal table to CPU1.
    IPC_sendCommand(IPC_CPU2_L_CPU1_R, IPC_FLAG1, false, 0, 0,
                    (uint32_t)(SinTable[SinPhase++ & LUT_MASK] >> (16 - DAC_OUTPUT_BITS)));
                    
    // Toggle LED2 at a rate of 1Hz.
    if (LedCtr2++ >= 50000) {
        //GPIO_togglePin(DEVICE_GPIO_PIN_LED2);
        LedCtr2 = 0;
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

    // Clear any IPC flags if set already
    IPC_clearFlagLtoR(IPC_CPU2_L_CPU1_R, IPC_FLAG_ALL);
    
    // Enable IPC0 interrupt.
    IPC_registerInterrupt(IPC_CPU2_L_CPU1_R, IPC_INT0, ipc0_ISR);
    
    // Make sure that LED2 is set high to complement LED1
    GPIO_writePin(DEVICE_GPIO_PIN_LED2, 0);

    // Enable Global Interrupt (INTM) and realtime interrupt (DBGM)
    EINT;
    ERTM;

    // Synchronize both the cores.
    IPC_sync(IPC_CPU2_L_CPU1_R, IPC_FLAG17);


    /*// pre-baked stuff
    //{il0, vcs0, vcp0} = {0,  -4.22*10, 10}
    float32_t il0 = 0;
    float32_t vcs0 = -42.2;
    float32_t vcp0 = 10;
    //cs1 = 1.216*10^(-9)
    float32_t cs1 = 0.000000001216;
    //cp1 = 5.168*10^(-9) + .5*10^(-9)
    float32_t cp1 = 0.000000005168 + 0.0000000005;
    //l1 = .00158
    float32_t l1 = 0.00158;              //<- unused, inlined
    //ws1 = 1/Sqrt[l1*cs1]
    float32_t ws1 = 1/sqrtf(((float32_t)l1)*cs1);
    //wp1 = Sqrt[(cs1+ cp1)/(l1*cs1*cp1)]
    float32_t wp1 = sqrtf((float32_t)((cs1+cp1)/(((float32_t)l1)*cs1*cp1)));
    //cout = 10^(-6) (*effective, not just output capacitor*)
    //float32_t cout = 10^(-6);             //<- unused, inlined
    //cout02cs = cout/(2*cs1)
    float32_t mcout02cs = -(0.000001) / (2*cs1);
    //P[cp_, cs_, wp_, ws_] = -(1/2)-(cp (wp+ws))/(2 cs ws)
    //Q[cp_, cs_, wp_, ws_] = (cp wp-(cp+cs) ws)/(2 cs ws)
    //P1 = P[cp1, cs1, wp1, ws1] 
    //Q1 = Q[cp1, cs1, wp1, ws1] 
    float32_t P1 = -(0.5)-(cp1*(wp1+ws1))/(2*cs1*ws1);
    float32_t Q1 = (cp1*wp1-(cp1+cs1)*ws1)/(2*cs1*ws1);
    //P1pQ1 = P1 + Q1
    float32_t P1pQ1 = P1+Q1;
    //P1mQ1 = P1 - Q1
    float32_t P1mQ1 = P1-Q1;
    //mP1PQ1r = -(1/(P1+Q1))
    float32_t mP1PQ1r = -(1/(P1+Q1));
    //P1PQ1r = 1/(P1+Q1)
    float32_t P1PQ1r = -mP1PQ1r;
    //P1mQ1r = 1/(P1-Q1)
    float32_t P1mQ1r = 1/(P1-Q1);
    //P1smQ1sr = 1/(P1^2-Q1^2)
    float32_t P1smQ1sr = 1/((P1*P1)-(Q1*Q1));
    //P1dP1smQ1s = P1/(P1^2-Q1^2)
    float32_t P1dP1smQ1s = P1 * P1smQ1sr;

    //mQ1dP1smQ1s = -Q1/(P1^2-Q1^2)
    float32_t mQ1dP1smQ1s = -Q1 * P1smQ1sr;
    //P14od = P1^4/(P1^2-Q1^2)^2
    float32_t P14od = P1dP1smQ1s * P1dP1smQ1s * P1 * P1;
    //P13Q1od = (P1^3*Q1)/(P1^2-Q1^2)^2
    float32_t P13Q1od = P1dP1smQ1s * P1dP1smQ1s * Q1 * P1;
    //P12Q12od = (P1^2 Q1^2)/(P1^2-Q1^2)^2
    float32_t P12Q12od = P1dP1smQ1s * P1dP1smQ1s * Q1 * Q1;
    //P1Q13od = (P1 Q1^3)/(P1^2-Q1^2)^2
    float32_t P1Q13od = P1dP1smQ1s * P1smQ1sr * Q1 * Q1 * Q1;
    //Q14od = Q1^4/(P1^2-Q1^2)^2
    float32_t Q14od = mQ1dP1smQ1s * mQ1dP1smQ1s * Q1 * Q1;

    //P13od = P1^3/(P1^2-Q1^2)^2
    float32_t P13od = P1dP1smQ1s * P1dP1smQ1s * P1;
    //P12Q1od = (P1^2 Q1)/(P1^2-Q1^2)^2
    float32_t P12Q1od = P1dP1smQ1s * P1dP1smQ1s * Q1;
    //P1Q12od = (P1 Q1^2)/(P1^2-Q1^2)^2
    float32_t P1Q12od = P1dP1smQ1s * P1smQ1sr * Q1 * Q1;
    //Q13od = Q1^3/(P1^2-Q1^2)^2
    float32_t Q13od = mQ1dP1smQ1s * mQ1dP1smQ1s * Q1;
    //P1tQ1t4oP1pQ1 = (4 P1 Q1)/(P1 + Q1) (*always should be -1*)
    float32_t P1tQ1t4oP1pQ1 = -1;
    //P1tQ1 = P1 Q1
    float32_t P1tQ1 = P1*Q1;

    //1/(P1+Q1)
    //(mQ1dP1smQ1s+P1dP1smQ1s)
    //-1/(P1-Q1)
    //(mQ1dP1smQ1s-P1dP1smQ1s)
    //Z[r_, cs_, ws_] = (r+I cs ws)/(r-I cs ws)
    //z1 = Z[0.0000/(vcs0-vcp0), cs1, ws1]
    //U = {{0, I cp1 wp1, -I cp1 wp1}, {1, -cp1/cs1, -cp1/cs1}, {1, 1, 1}}
    //V = {{0, -I cs1 ws1, I cs1 ws1}, {1, 1, 1}, {1, 0, 0}}
    //{s0, t0, u0} = Inverse[U] . {il0, vcs0, vcp0}
    //u0t2r = 1/(2 u0)
    float32_t pi = 3.141592654;
    float32_t Pi = pi;
    float32_t s0 = (vcp0*cp1+vcs0*cs1)/(cp1+cs1);
    float32_t u0 = (vcp0- vcs0)*cs1/(2*(cp1+cs1));
    float32_t u0t2r = 1/(2*u0); // IMPORTANT!!! <- THIS IS WRONG, Will need the inverse of U directly
    //ws1r = 1/ws1
    float32_t ws1r = 1/ws1;
    //fs1r = 2*Pi*ws1r
    float32_t fs1r = 2 * pi * ws1r;
    //wp1r = 1/wp1
    float32_t wp1r = 1/wp1;
    //fp1r = 2*Pi*wp1r
    float32_t fp1r = 2 * pi * wp1r;
    //pi = Pi
    //pi2 = 2 Pi
    float32_t pi2 = 2 * pi;
    float32_t pi2r = 1/pi2;*/

    while (1) {
        NOP;
        //volatile float32_t Vn = 4.5;
        //volatile float32_t Vdes = 4.55;
        //calculate_times(Vn, Vdes);
        /*// reg3 = Vdes - Vn (*Real Vinc*)
        float32_t reg3 = Vdes - Vn;
        // (*branch based on if positive or negative*)
        // qnb = If[reg3>0, -1, 1]
        
        float32_t qnb = (reg3>0) ? -1 : 1;
        //float32_t qnb_greater_than_zero = (reg3>0) ? (float32_t)0xFFFFFFFF : (float32_t)0x00000000;

        // mp5tVn = -.5*Vn (*Real Predicted Voltage-.5. Goes to Memory*)
        float32_t mp5tVn = -0.5 * Vn;
        // reg1 = (Vn-s0)*u0t2r (*Real cs1*)
        float32_t reg1 = (Vn-s0)*u0t2r;
        // reg0 = Sqrt[1-reg1*reg1]*qnb (*Real sn1*)
        float32_t reg0 = sqrtf((1-(reg1*reg1)))*qnb;
        // reg2 = P1pQ1*reg1*u0 (*Real (P+Q)*u0*cs1*)
        float32_t reg2 = P1pQ1 * reg1 * u0;
        // reg3 = -qnb*reg3*cout02cs + reg2 (*Real vect2ar*)
        reg3 = qnb*reg3*mcout02cs + reg2;
        // reg4 = reg2*reg2 (*Real t1r*t1r*)
        float32_t reg4 = reg2*reg2;
        // reg5 = reg3*reg3 (*real vect2ar2*)
        float32_t reg5 = reg3*reg3;
        // time1 = fp1r*If[qnb>0, Mod[Arg[reg1 + reg0 * I]/2/Pi, 1], 1-Mod[Arg[reg1 + reg0 * I]/2/Pi, 1]]
        float32_t temp_tan = atan2f(reg0, -reg1);
        time1 = wp1r*(pi-temp_tan*qnb);
        //time1 = fp1r * (temp_tan + (qnb_less_than_or_equal_to_zero & (1 - (2 * temp_tan))));
        // ph1c = reg1 - reg0*I (*imaginary, Goes to Memory*)
        struct complex_float ph1c;
        ph1c.real = reg1;
        ph1c.imaginary = -1 * reg0;
        // reg1 = reg1 + reg0*I (*imaginary, Goes to Memory*)
        struct complex_float reg1c;
        reg1c.real = reg1;
        reg1c.imaginary = reg0;
        // ph1 = reg1 (*imaginary, storing in memory*)
        struct complex_float ph1 = reg1c;
        // reg0 = P1mQ1*u0*reg0 (*u1i*)
        reg0 = P1mQ1*u0*reg0;
        // ph12 = reg1*reg1 (*imaginary cmplx multiply, goes to memory*)
        struct complex_float ph12;
        ph12 = cmul(reg1c, reg1c);
        // reg1 = reg1-1 (*ph1 - 1, cmplx add*)
        reg1c.real -= 1;
        // ph1m1 = reg1 (*imaginary, storing in memory*)
        float32_t ph1m1real = reg1c.real;
        struct complex_float ph1m1 = reg1c;
        // reg1 = reg4 + reg0*reg0 (*real, ab2u2*)
        reg1 = reg4 + reg0*reg0;
        // tuang1 = reg2 + reg0*I (*imaginary, goes to memory*)
        struct complex_float tuang1;
        tuang1.real = reg2;
        tuang1.imaginary = reg0;
        // reg3 = reg3/reg1 (*vect2arnorm*)
        reg3 = reg3/reg1;
        // reg1 = Sqrt[reg1/reg5 - 1] (*root2*)
        reg1 = sqrtf((reg1/reg5) - 1);
        // reg2 = reg2*reg3 (*realtreal2*)
        reg2 = reg2*reg3;
        // reg0 = reg0*reg3 (*realtim2*)
        reg0 = reg0*reg3;
        // reg4 = -reg0 (*-realtim2*)
        reg4 = -reg0;
        // reg0 = reg1*reg0 (*root2trti*)
        reg0 = reg1*reg0;
        // reg1 = reg1*reg2 (*root2trtr*)
        reg1 = reg1*reg2;
        // reg5 = reg4+ reg1 (*sn21*)
        reg5 = reg4+ reg1;
        // reg3 = reg2 - reg0 (*cs22*)
        reg3 = reg2 - reg0;
        // reg0 = reg2 + reg0 (*cs21*)
        reg0 = reg2 + reg0;
        // reg1 = reg4 - reg1 (*sn22*)
        reg1 = reg4 - reg1;
        // reg2 = If[Xor[(reg5>0), qnb>0]==Xor[(reg1>0) , qnb>0],Xor[(reg0<reg1),Xor[(reg5>0),  (qnb>0)]],Xor [(reg5>0), ( qnb>0)]]  
        //          (*choice2=If[Xor[(sn21>0), qnb>0]==Xor[(sn22>0) , qnb>0],Xor[(cs21<cs22),Xor[(sn21>0),  (qnb>0)]],Xor [(sn21>0), ( qnb>0)]]*)      
        //             (*bool, choice2, not sure how to most efficiently do this.*)
        bool reg2b = ((reg5>0) == (reg1>0)) ? (reg0<reg1)^((reg5>0)^(qnb>0)) : ((reg5>0)^(qnb>0)); // did a k-map to simplify, compiler will make much better
        // reg1 = If[reg2, reg1, reg5] (*sn2*)
        reg1 = reg2b ? reg1 : reg5;
        // reg0 = If[reg2, reg3, reg0] (*cs2*)
        reg0 = reg2b ? reg3 : reg0;
        // time2 = fs1r*If[qnb>0, Mod[Arg[reg0 + reg1 * I]/2/Pi, 1], 1-Mod[Arg[reg0 + reg1 * I]/2/Pi, 1]] (*to memory*)
        temp_tan = atan2f(reg1, -reg0);
        time2 = ws1r*(pi-temp_tan*qnb);
        //time2 = fs1r * (temp_tan + (float32_t)(qnb_less_than_or_equal_to_zero & (1 - (2 * temp_tan))));
        // reg5  = reg0 - I*reg1 (*imaginary ph2c*)
        struct complex_float reg5c;
        reg5c.real = reg0;
        reg5c.imaginary = -1 * reg1;
        // reg0 = reg0 + I*reg1 (*ph2, send to memory*)
        struct complex_float reg0c;
        reg0c.real = reg0;
        reg0c.imaginary = reg1;
        // ph2 = reg0 (*imaginary, sending to memory*)
        struct complex_float ph2 = reg0c;
        // reg2 = ph1*reg0 (*imaginary ph1ph2, send to memory*)
        struct complex_float reg2c;
        reg2c = cmul(ph1, reg0c);
        // ph1ph2 = reg2 (*imaginary, sending to memory*)
        struct complex_float ph1ph2 = reg2c;
        // reg3 = reg0*reg0 (*imaginary, ph22, send to memory*)
        struct complex_float reg3c;
        reg3c = cmul(reg0c, reg0c);
        // ph22 = reg3 (*imaginary, sending to memory*)
        struct complex_float ph22 = reg3c;
        // ph1tph2c = ph1*reg5  (*imaginary, sending to memory*)
        struct complex_float ph1tph2c;
        ph1tph2c = cmul(ph1, reg5c);
        // ph2pph1m1 = reg0 + ph1m1 (*imaginary, ph2pph1m1, send to memory*)
        struct complex_float ph2pph1m1;
        ph2pph1m1.real = reg0c.real + ph1m1.real;
        ph2pph1m1.imaginary = reg0c.imaginary + ph1m1.imaginary;
        // ph2tph1m1 = reg0*ph1m1 (*sending to memory*)
        struct complex_float ph2tph1m1;
        ph2tph1m1 = cmul(reg0c, ph1m1);
        // reg0 = reg0*tuang1 (*tu12 = ph2*tuang1*)
        reg0c = cmul(reg0c, tuang1);
        // reg4 = Re[reg0]*P1PQ1r (*Real t2r*)
        reg4 = reg0c.real * P1PQ1r;
        // reg0 = Im[reg0]*P1mQ1r (*real u2i*)
        reg0 = reg0c.imaginary * P1mQ1r;
        // reg2 = Conjugate[reg2] (*ph1cph2c, send to memory*)
        reg2c.imaginary = -1 * reg2c.imaginary;
        // ph1cph2c = reg2 (*imaginary, sending to memory*)
        struct complex_float ph1cph2c = reg2c;
        // reg1 = reg3-1 (*imaginary, ph22m1, send to memory*)
        reg1c = reg3c;
        reg1c.real -= 1;
        // ph22m1 = reg1 (*imaginary, sending to memory*)
        struct complex_float ph22m1 = reg1c;
        // ph12ph22 = reg3*ph12 (*imaginary, send to memory*)
        struct complex_float ph12ph22;
        ph12ph22 = cmul(reg3c, ph12);
        // PQ2Dph1cph2c = reg2*P1Q12od (*imaginary, send to memory*)
        struct complex_float PQ2Dph1cph2c;
        PQ2Dph1cph2c.imaginary = reg2c.imaginary * P1Q12od;
        PQ2Dph1cph2c.real = reg2c.real * P1Q12od;
        // ph22m1tph12 = reg1*ph12 (*imaginary, send to memory*)
        struct complex_float ph22m1tph12;
        ph22m1tph12 = cmul(reg1c, ph12);
        // ph22m1pph12 = reg1+ph12 (*imaginary, send to memory*)
        struct complex_float ph22m1pph12;
        ph22m1pph12.real = reg1c.real + ph12.real;
        ph22m1pph12.imaginary = reg1c.imaginary + ph12.imaginary;
        // reg2 = mp5tVn+ reg4 (*real, vect3ar*)
        reg2 = mp5tVn + reg4;
        // reg3 = reg0*reg0 (*real, u2i*u2i*)
        reg3 = reg0*reg0;
        // reg1 = reg3  + reg4*reg4(*real, ab2u3*)
        reg1 = reg3 + reg4*reg4;
        // reg5 = reg2*reg2 (*real, vect3ar2*)
        reg5 = reg2*reg2;
        // reg2 = reg2/reg1 (*vect3arnorm*)
        reg2 = reg2/reg1;
        // reg1 = Sqrt[reg1/reg5-1] (*root3*)
        reg1 = sqrtf(reg1/reg5 - 1);
        // reg4 = reg4*reg2 (*realtreal3*)
        reg4 = reg4*reg2;
        // reg0 = reg0*reg2 (*realtim3*)
        reg0 = reg0*reg2;
        // reg2 = -reg0 (*-realtim3*)
        reg2 = -1 * reg0;
        // reg0 = reg0*reg1 (*root3trti*)
        reg0 = reg0*reg1;
        // reg1 = reg4*reg1 (*root3trtr*)
        reg1 = reg4*reg1;
        // reg3 = reg2 + reg1 (*sn31*)
        reg3 = reg2+reg1;
        // reg1 = reg2 - reg1 (*sn32*)
        reg1 = reg2 - reg1;
        // reg5 = reg0 + reg4 (*cs31*)
        reg5 = reg0 + reg4;
        // reg0 = reg4 - reg0 (*csr32*)
        reg0 = reg4 - reg0;
        // reg2=If[Xor[(reg3>0), qnb>0]==Xor[(reg1>0) , qnb>0],Xor[(reg5<reg0),Xor[(reg3>0),  (qnb>0)]],Xor [(reg3>0), ( qnb>0)]] (*bool choice3*)
        reg2b = ((reg3>0) == (reg1>0)) ? (reg5<reg0)^((reg3>0)^(qnb>0)) : ((reg3>0)^(qnb>0));
        // reg1 = If[reg2, reg1, reg3] (*sn3*)
        reg1 = reg2b ? reg1 : reg3;
        // reg0 = If[reg2, reg0, reg5] (*cs3*)
        reg0 = reg2b ? reg0 : reg5;
        // time3 = fp1r*If[qnb>0, Mod[Arg[reg0 + reg1* I]/2/Pi, 1], 1-Mod[Arg[reg0 + reg1 * I]/2/Pi, 1]]  (*to memory*)
        temp_tan = atan2f(reg1, -reg0);
        time3 = wp1r*(pi-temp_tan*qnb);
        //time3 = fp1r * (temp_tan + (qnb_less_than_or_equal_to_zero & (1 - (2 * temp_tan))));
        // reg2 = reg0 - reg1*I (*imaginary, ph3c*)
        reg2c.real = reg0;
        reg2c.imaginary =  -1 * reg1;
        // ph3c = reg2 (*imaginary*)
        struct complex_float ph3c = reg2c;
        // reg1 = reg0 + reg1*I (*imaginary, ph3*)
        reg1c.real = reg0;
        reg1c.imaginary = reg1;
        // ph3 = reg1 (*imaginary*)
        struct complex_float ph3 = reg1c;
        // ph32 = reg1*reg1 (*imaginary*)
        struct complex_float ph32;
        ph32 = cmul(reg1c, reg1c);
        // ph1cph2cph3c = reg2*ph1cph2c (*imaginary*)
        struct complex_float ph1cph2cph3c;
        ph1cph2cph3c = cmul(reg2c, ph1cph2c);
        // ph3m1 = reg1-1 (*imaginary*)
        struct complex_float ph3m1 = reg1c;
        ph3m1.real -= 1;

        // reg2 = ph1cph2cph3c*(P14od + P12Q12od*((ph32+ph12)*ph22m1 - (ph22+ph12ph22*ph32)))+Q14od*ph1tph2c*ph3  (*imaginary, m3, save to memory*)
        // here we go... This is m3
        
        reg2c = cadd(cmul(ph1cph2cph3c, csadd(P14od, csmul(P12Q12od, csub(cmul(ph22m1, cadd(ph32, ph12)), cadd(ph22, cmul(ph12ph22, ph32)))))), csmul(Q14od, cmul(ph1tph2c, ph3)) );
        //test1 = reg2c.real;
        //test2 = reg2c.imaginary;
        struct complex_float m3 = reg2c;
        // reg0 = Re[P13od*(ph1m1 + ph1ph2*ph3m1) + P12Q1od*ph1cph2cph3c*(ph3m1+ph2tph1m1*ph3+ph22m1tph12*ph3m1) + P1Q12od*ph1cph2c*(ph1ph2 - ph22m1*ph3m1 - ph12*(ph2+ph3m1)) + Q13od*ph1c*ph3c*(ph2 - ph3*(ph2pph1m1))] (*real, real part of k3, save to memory*)
        // mama mia, here we go again, this gives us k3

        // Term 1: P13od*(ph1m1 + ph1ph2*ph3m1)
        // Real part: P13o2*(ph1m1.real + real (ph1ph2*ph3m1))
        // t3     = ph1ph2 * ph3m1;
        float32_t temp1 = P13od* (ph1m1real+ cmulrealp(ph1ph2, ph3m1));
        //test3 = temp1;
        // Term 2: P12Q1od*ph1cph2cph3c*(ph3m1 + ph2tph1m1*ph3 + ph22m1tph12*ph3m1)        
        float32_t temp2 = P12Q1od*cmulrealp(ph1cph2cph3c, cadd(cadd(ph3m1,cmul(ph2tph1m1, ph3)), cmul(ph22m1tph12, ph3m1)));
        //test4 = temp2;
        // Term 3: P1Q12od*ph1cph2c*(ph1ph2 - ph22m1*ph3m1 - ph12*(ph2+ph3m1))
        float32_t temp3 = P1Q12od*cmulrealp(ph1cph2c, csub(ph1ph2, cadd(cmul(ph22m1, ph3m1), cmul(ph12, cadd(ph2, ph3m1)))));
        //test5 = temp3;
        
        // Term 4: Q13od*ph1c*ph3c*(ph2 - ph3*(ph2pph1m1))
        float32_t temp4 = Q13od*cmulrealp(ph1c, cmul(ph3c, csub(ph2, cmul(ph3, ph2pph1m1)))); 
        //test6 = temp4;
        // reg0=result
        reg0 = temp1+temp2+temp3+temp4;
        //test7 = reg0;
        // rek3 = reg0 (*save to memory*)
        float32_t rek3 = reg0;
        // reg1 = ph1cph2cph3c*(P1Q13od*(ph22 - ph22m1pph12*ph32) + P13Q1od*(ph12*(ph22*ph32-ph22m1)-1)) (*imaginary, n3*)
        // t2 = P13Q1od*(ph12*(ph22*ph32-ph22m1)-1)
        struct complex_float t2 = cmul(ph12, csub(cmul(ph22, ph32), ph22m1));
        t2.real -= 1;
        t2 = csmul(P13Q1od, t2);
        reg1c = cmul(ph1cph2cph3c, cadd(csmul(P1Q13od, csub(ph22, cmul(ph22m1pph12, ph32))), t2));
        // reg3 =P1tQ1*reg2 (*imaginary, P*Q*m3*)
        reg3c = csmul(P1tQ1, reg2c);
        //test8 = reg1c.real;
        //test9 = reg1c.imaginary;
        // reg4 = Conjugate[reg1] (*imaginary, o3, save to memory*)
        struct complex_float reg4c;
        reg4c.real = reg1c.real;
        reg4c.imaginary = -1 * reg1c.imaginary;
        // o3 = reg4 (*imaginary, saving to memory*)
        struct complex_float o3 = reg4c;
        // reg2 = reg2 + reg1 (*imaginary, m3 + n3*)
        reg2c = cadd(reg2c, reg1c);
        // reg4 = reg4*reg2 (*imaginary, m3pn3*o3*)
        reg4c = cmul(reg4c, reg2c);
        // reg0 = -2*reg0 (* -j3pk3*)
        reg0 = -2 * reg0;
        // reg2 = reg2*reg4 + reg1  (* n3 + m3pn32o*)
        reg2c = cadd(cmul(reg2c, reg4c), reg1c);
        // reg4 = reg4 + 1 (*m3pn3o+1*)
        reg4c.real += 1;
        // reg5 = reg0*reg0 (*real, j3pk3*j3pk3*)
        reg5 = reg0*reg0;
        // reg0 = reg0*reg4 (*imaginary, denom4b*)
        reg0c = csmul(reg0, reg4c);
        // reg3 = reg3*reg5 (*P*Q*j3pk3*j3pk3*m3*)
        reg3c = csmul(reg5, reg3c);
        // reg2 = reg2+reg3 (*num4b*)
        reg2c = cadd(reg2c, reg3c);
        // reg1 = Conjugate[reg2] (*imaginary, num4bc*)
        reg1c.real = reg2c.real;
        reg1c.imaginary = -1 * reg2c.imaginary;
        // reg0 = reg0*reg1 (*denom4*)
        reg0c = cmul(reg0c, reg1c);
        // reg2 = Re[reg2*reg1] (*real, num4*)
        reg2 = cmul(reg2c, reg1c).real;
        // reg1 = Im[reg0] (*real, denom4i*)
        reg1 = reg0c.imaginary;
        // reg0 = Re[reg0] (*real, denom4r*)
        reg0 = reg0c.real;
        // reg4 = reg1*reg1 (*real, denom4i*denom4i*)
        reg4 = reg1 * reg1;
        // reg3 = reg0*reg0+reg4 (*abdenom42*)
        reg3 = reg0*reg0 + reg4;
        // reg5 = reg2*reg2 (*real, vect4ar2*)
        reg5 = reg2*reg2;
        // reg2 = reg2/reg3 (*num4norm*)
        reg2 = reg2/reg3;
        // reg3 = Sqrt[reg3/reg5-1] (*root4*)
        reg3 = sqrtf(reg3/reg5 -1);
        // reg0 = reg0*reg2 (*realtreal4*)
        reg0 = reg0*reg2;
        // reg2 = reg2*reg1 (*realtim4*)
        reg2 = reg2*reg1;
        // reg4 = -reg2 (*-realtim4*)
        reg4 = -1 * reg2;
        // reg2 = reg2*reg3 (*root4trti*)
        reg2 = reg2*reg3;
        // reg3 = reg0*reg3 (*root4trtr*)
        reg3 = reg0*reg3;
        // reg5 = reg4 + reg3 (*real, sn41*)
        reg5 = reg4+reg3;
        // reg3 = reg4 - reg3 (*sn42*)
        reg3 = reg4 - reg3;
        // reg1 = reg2 + reg0 (*real, cs41*)
        reg1 = reg2 + reg0;
        // reg0 = reg0 - reg2 (*cs42*)
        reg0 = reg0-reg2;
        // reg2=If[Xor[(reg5>0), qnb>0]==Xor[(reg3>0) , qnb>0],Xor[(reg1<reg0),Xor[(reg5>0),  (qnb>0)]],Xor [(reg5>0), ( qnb>0)]] (*bool choice4*)
        reg2b = ((reg5>0) == (reg3>0)) ? (reg1<reg0)^((reg5>0)^(qnb>0)) : ((reg5>0)^(qnb>0));
        // reg3 = If[reg2, reg3, reg5] (*sn4*)
        reg3 = reg2b ? reg3 : reg5;
        // reg0 = If[reg2, reg0, reg1] (*cs4*)
        reg0 = reg2b ? reg0 : reg1;
        // time4 = fs1r*If[qnb>0, Mod[Arg[reg0 + reg3* I]/2/Pi, 1], 1-Mod[Arg[reg0 + reg3 * I]/2/Pi, 1]]  (*to memory*)
        temp_tan = atan2f(reg3, -reg0);
        time4 =  ws1r*(pi-temp_tan*qnb);
        // reg1 = (reg0 - I*reg3)*m3 (*imaginary, m3n*)
        reg1c.real = reg0;
        reg1c.imaginary = -1 * reg3;
        reg1c = cmul(reg1c, m3);
        // reg0 = (reg0+I*reg3)*o3 (*imaginary, o3n*)
        reg0c.real = reg0;
        reg0c.imaginary = reg3;
        reg0c = cmul(reg0c, o3);
        // reg5 = reg0 + reg1 (*imaginary, m3n + o3n*)
        reg5c = cadd(reg0c, reg1c);
        // reg2 = P1dP1smQ1s*reg1 (*P/(P^2-Q^2)*m3n*)
        reg2c = csmul(P1dP1smQ1s, reg1c);
        // reg4  =  P1dP1smQ1s *reg0 (*P/(P^2 - Q^2)*o3n*)
        reg4c = csmul(P1dP1smQ1s, reg0c);
        // reg3 = mQ1dP1smQ1s*reg1 + reg4 (*imaginary, o4*)
        reg3c = cadd(reg4c, csmul(mQ1dP1smQ1s, reg1c));

        // reg0 = mQ1dP1smQ1s*reg0+reg2  (*m4*)
        reg0c = cadd(reg2c, csmul(mQ1dP1smQ1s, reg0c));

        // reg1 = P1PQ1r*Re[reg5] - rek3 (*-re(k4)*)
        reg1 = P1PQ1r*reg5c.real - rek3;

        // reg2 = Conjugate[reg3] + reg0(*imaginary, n4, save to memory*)
        reg2c.real = reg3c.real;
        reg2c.imaginary = -1 * reg3c.imaginary;
        reg2c = cadd(reg2c, reg0c);
        // m4pn4 = reg2 (*saving to memory*)
        struct complex_float m4pn4 = reg2c;
        // reg0 = reg1*reg0 (*num5b*)
        reg0c = csmul(reg1, reg0c);
        // reg3 = reg2*reg3+P1smQ1sr (*denom5b*)
        reg3c = cmul(reg2c, reg3c);
        reg3c.real += P1smQ1sr;
        // reg1 = Conjugate[reg0] (*imaginary, num5bc*
        reg1c.real = reg0c.real;
        reg1c.imaginary = -1 * reg0c.imaginary;
        // reg3 = reg3*reg1 (*denom5*)
        reg3c = cmul(reg3c, reg1c);

        // reg0 = Re[reg0*reg1] (*real, num5*)
        reg0 = cmulrealp(reg0c, reg1c);

        // reg2 = Re[reg3] (*real, denom5r*)
        reg2 = reg3c.real;
        // reg3 = Im[reg3] (*real, denom5i*)
        reg3 = reg3c.imaginary;
        // reg4 = reg3*reg3(*real, denom5i*denom5i*)
        reg4 = reg3*reg3;
        // reg1 = reg2*reg2+reg4 (*abdenom52*)
        reg1 = reg2*reg2+reg4;
        // reg5 = reg0*reg0 (*rect5ar2*)
        reg5 = reg0 * reg0;
        // reg0 = reg0/reg1 (*num5norm*)
        reg0 = reg0/reg1;
        // reg1 = Sqrt[reg1/reg5 - 1] (*root5*)
        reg1 = sqrtf(reg1/reg5 - 1);
        // reg2 = reg2*reg0 (*realtreal5*)
        reg2 = reg2*reg0;
        // reg0 = reg3*reg0 (*realtim5*)
        reg0 = reg3*reg0;
        // reg5 = -reg0 (*-realtim5*)
        reg5 = -1 * reg0;
        // reg0 = reg0*reg1 (*root5trti*)
        reg0 = reg0*reg1;
        // reg1 = reg1*reg2 (*root5trtr*)
        reg1 = reg1*reg2;
        // reg4 = reg5 +reg1 (*sn51*)
        reg4 = reg5 +reg1;
        // reg1 = reg5 - reg1 (*sn52*)
        reg1 = reg5 - reg1;
        // reg3 = reg0 + reg2 (*cs51*)
        reg3 = reg0 + reg2;
        // reg0 = reg2 - reg0 (*cs52*)
        reg0 = reg2 - reg0;
        // reg2=If[Xor[(reg4>0), qnb>0]==Xor[(reg1>0) , qnb>0],Xor[(reg3<reg0),Xor[(reg4>0),  (qnb>0)]],Xor [(reg4>0), ( qnb>0)]] (*bool, choice5*)
        reg2b = ((reg4>0) == (reg1>0)) ? (reg3<reg0)^((reg4>0)^(qnb>0)) : ((reg4>0)^(qnb>0));
        // reg1 = If[reg2, reg1, reg4] (*sn5*)
        reg1 = reg2b ? reg1 : reg4;
        // reg0 = If[reg2, reg0, reg3] (*cs5*)
        reg0 = reg2b ? reg0 : reg3;
        //test1 = reg1;
        //test2 = reg0;
        // time5 = fp1r*If[qnb>0, Mod[Arg[reg0 + reg1* I]/2/Pi, 1], 1-Mod[Arg[reg0 + reg1* I]/2/Pi, 1]]  (*to memory*)
        temp_tan = atan2f(reg1, -reg0);
        time5 = wp1r*(pi-temp_tan*qnb);
        //time5 = fp1r * (temp_tan + (qnb_less_than_or_equal_to_zero & ()(1 - (2 * temp_tan))));
        // reg0 = m4pn4*(reg0 -  reg1*I) (*(m4+n4)*ph5c*)
        reg0c.real = reg0;
        reg0c.imaginary = -1 * reg1;
        reg0c = cmul(m4pn4, reg0c);
        // reg1 = P1pQ1*Re[reg0] (*real, cs6*)
        reg1 = P1pQ1 * reg0c.real;
        // reg0 = P1mQ1*Im[reg0] (*real, sn6*)
        reg0 = P1mQ1 * reg0c.imaginary;
        // time6 = fs1r*If[qnb>0, Mod[Arg[reg1 + reg0* I]/2/Pi, 1], 1-Mod[Arg[reg1 + reg0* I]/2/Pi, 1]]  (*to memory*)
        temp_tan = atan2f(reg0, -reg1);
        time6 = ws1r*(pi-temp_tan*qnb);
        //time6 = fs1r * temp_tan + (qnb_less_than_or_equal_to_zero & (1 - (2 * temp_tan)));


        //printf("times 1-6: %f, %f, %f, %f, %f, %f", time1, time2, time3, time4, time5, time6);
        //uint32_t timespent = CPUTimer_getTimerCount(CPUTIMER1_BASE);
        if (time1 != time2 && time3 != time4 && time5 != time6) {
            GPIO_togglePin(myGPIO0);
            count++;
            //if (timespent == 0) {break;}
            if (count > 100000) {
                count = 0;
                GPIO_togglePin(DEVICE_GPIO_PIN_LED2);
            }
        }*/
    }
}

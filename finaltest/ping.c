 /**
 * Driver for ping sensor
 * @file ping.c
 * @author
 */

#include "ping.h"
#include "Timer.h"
#include "lcd.h"

// Global shared variables
// Use extern declarations in the header file
volatile float pulse_width = 0;
volatile uint32_t g_start_time = 0;
volatile uint32_t g_end_time = 0;
volatile enum{LOW, HIGH, DONE} g_state = LOW; // State of ping echo pulse

void ping_init (void){

      SYSCTL_RCGCGPIO_R |= 0x02;
      SYSCTL_RCGCTIMER_R |= 0x08;
      while ((SYSCTL_PRGPIO_R & 0x02) == 0){}
      while ((SYSCTL_PRTIMER_R & 0x08) == 0){}

      GPIO_PORTB_DIR_R &= ~0x08;
      GPIO_PORTB_AFSEL_R |= 0x08;
      GPIO_PORTB_DEN_R |= 0x08;
      GPIO_PORTB_PCTL_R&= ~0xF000;
      //GPIO_PORTB_AMSEL_R &= ~0x08;
      GPIO_PORTB_PCTL_R |= (0x07 << 12);




    // Configure and enable the timer
    TIMER3_CTL_R &= ~0x100; ; //Timer B is Disabled, TBEVENT set to Positive and Negative
    TIMER3_CFG_R = 0x4; // sets timer width, with control by AMR and BMR
    TIMER3_TBMR_R = 0x7; //Edge Time on, Capture Mode On
    TIMER3_TBILR_R = 0xFFFF; //Resets and Loads to Max
    TIMER3_TBPR_R = 0xFF; //Resets and Loads to Max
    TIMER3_CTL_R |= 0xC00;
    //Configure the Interrupts
    TIMER3_IMR_R |= 0x400; //Enable Interupts
    TIMER3_ICR_R |= 0x400; //Clear TBMIRS

    NVIC_PRI9_R |= 0x08; //Interupt Priorities. We were using 0x20  which set bit 5. we needed bit 3.
    NVIC_EN1_R |= (1 << (36-32)); // we were using 0b1000. this was a wtf moment dawg. its bits 19, 17, 16,12 . ????????

    //Enable The Timer


    IntRegister(INT_TIMER3B, TIMER3B_Handler);
    IntMasterEnable();
    TIMER3_CTL_R |= 0x100; // enable the timer. Not 0x0D00
}

void ping_trigger (void){
    g_state = LOW;
    // Disable timer and disable timer interrupt
    TIMER3_CTL_R &= ~0x100;//Turn off bit 8 enable
    TIMER3_IMR_R &= ~0x400;//Turn off bit 10. We keept turning bit 11 off. we wanted timer capture mode interupt mask
    // Disable alternate function (disconnect timer from port pin)
    GPIO_PORTB_AFSEL_R &= ~0x08; // we were setting it to 0x00. tim not sure why that was breaking things.

    // YOUR CODE HERE FOR PING TRIGGER/START PULSE
    GPIO_PORTB_DIR_R |= 0x08;//set direction of B3 to output
    GPIO_PORTB_DATA_R|= 0x08; // pin 3 high???
    timer_waitMicros(5); //Wait 5 micros
    GPIO_PORTB_DATA_R &= ~0x8; // pin 3 low???
    GPIO_PORTB_DIR_R &= ~0x8;//set direction of B3 to input

    // Clear an interrupt that may have been erroneously triggered
    TIMER3_ICR_R = 0x400; // we just wanted bit 11. we were triggering bit 11,10,9,8.
    // Re-enable alternate function, timer interrupt, and timer
    GPIO_PORTB_AFSEL_R |= 0x08 ;
    TIMER3_IMR_R |= 0x400; //see above
    TIMER3_CTL_R |= 0x100;

    timer_waitMicros(700);
    TIMER3_TBILR_R = 0xFFFF; // set bit 15-bit 0 to high. this loads the counter for timer B.
    TIMER3_TBPR_R = 0xFF; // set bit 7 - bit 0 to high. this contains the 8 bit prescaler.
}

void TIMER3B_Handler(void){

    if (TIMER3_MIS_R & 0x400) { //unmasked timer b mode match interrupt occured. we were using RIS ( raw interrupt status);
        TIMER3_ICR_R |= 0x400;

       uint32_t time = TIMER3_TBV_R;



        if(g_state == LOW ){
            g_start_time = time;
            g_state = HIGH;
        } else if(g_state == HIGH){
            g_end_time = time;
            g_state = DONE;
            if(g_start_time>=g_end_time){
                pulse_width=g_start_time-g_end_time;
            }
            else{
                pulse_width=(g_end_time + (0xFFFFFF + 1))- g_start_time;
            }
        }
    }
}

float ping_getDistance (void){
    //g_state=LOW;
    ping_trigger();

    while(g_state != DONE){
        //lcd_printf("Waiting for done");
    }

    /*unsigned long clockPulses = 0;
       unsigned long offset = 0xFF<<16;
       float speedSound = 343.0;
       float timePerClock = .00000625;
       float reflectionTime = 0;

       ping_trigger();
       timer_waitMillis(50);
       if (g_start_time < g_end_time) {
           clockPulses = (g_start_time - g_end_time) + offset;
           reflectionTime = (clockPulses * timePerClock) / 2.0;
           lcd_printf("%.2f meters + overflow", reflectionTime * speedSound);
         //  lcd_printf("%.2f clock pulse", clockPulses);
           return reflectionTime * speedSound;
       }
       else {
           clockPulses = g_start_time - g_end_time;
           reflectionTime = (clockPulses * timePerClock) / 2.0;
           lcd_printf("%.2f meters", reflectionTime * speedSound);
          //lcd_printf("%.2f clock pulse", clockPulses);
           return reflectionTime * speedSound;
       }

    //delta time = g_start_time - g_end_time
     *
     */

    // YOUR CODE HERE
    float time_us= pulse_width*0.0625;
    float distance_cm = (time_us*0.0343)/2.0;
    lcd_printf("%.2f cm", distance_cm);
    return distance_cm;

}

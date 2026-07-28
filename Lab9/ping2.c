/**
 * Driver for ping sensor
 * @file ping.c
 * @author
 *

#include "ping.h"
#include "Timer.h"

// Global shared variables
// Use extern declarations in the header file

volatile uint32_t g_start_time = 0;
volatile uint32_t g_end_time = 0;
volatile enum{LOW, HIGH, DONE} g_state = LOW; // State of ping echo pulse

void ping_init (void){

      SYSCTL_RCGCGPIO_R |= 0x02;
      SYSCTL_RCGCTIMER_R |= 0x08;
      while ((SYSCTL_PRGPIO_R & 0x02) == 0);
      while ((SYSCTL_PRTIMER_R & 0x08) == 0);

      GPIO_PORTB_DIR_R &= ~0x08;
      GPIO_PORTB_AFSEL_R |= 0x08;
      GPIO_PORTB_DEN_R |= 0x08;
      GPIO_PORTB_AMSEL_R &= ~0x08;



    IntRegister(INT_TIMER3B, TIMER3B_Handler);

    IntMasterEnable();

    // Configure and enable the timer
    TIMER3_CTL_R |= 0x00000d00 ;
}

void ping_trigger (void){
    g_state = LOW;
    // Disable timer and disable timer interrupt
    TIMER3_CTL_R &= ~0x00000100;//Turn off bit 8 enable
    TIMER3_IMR_R &= ~0x00000800;//Turn off bit 11
    // Disable alternate function (disconnect timer from port pin)
    GPIO_PORTB_AFSEL_R =0x00;

    // YOUR CODE HERE FOR PING TRIGGER/START PULSE
    GPIO_PORTB_DIR_R |= 0x08;//set direction of B3 to output
    GPIO_PORTB_DATA_R|= 0x08; // pin 3 high???
    timer_waitMicros(5); //Wait 5 micros
    GPIO_PORTB_DATA_R &= ~0x08; // pin 3 low???
    GPIO_PORTB_DIR_R &= ~0x08;//set direction of B3 to input

    // Clear an interrupt that may have been erroneously triggered
    TIMER3_ICR_R = 0x00000F00;
    // Re-enable alternate function, timer interrupt, and timer
    GPIO_PORTB_AFSEL_R |= (1<<3) ;
    TIMER3_IMR_R |= 0x00000800;
    TIMER3_CTL_R |= 0x00000100;
}

void TIMER3B_Handler(void){

  // YOUR CODE HERE
  // As needed, go back to review your interrupt handler code for the UART lab.
  // What are the first lines of code in the ISR? Regardless of the device, interrupt handling
  // includes checking the source of the interrupt and clearing the interrupt status bit.
  // Checking the source: test the MIS bit in the MIS register (is the ISR executing
  // because the input capture event happened and interrupts were enabled for that event?
  // Clearing the interrupt: set the ICR bit (so that same event doesn't trigger another interrupt)
  // The rest of the code in the ISR depends on actions needed when the event happens.
    if()

}

float ping_getDistance (void){

    ping_trigger();

    //While portbdatar channel 3 is low
        //wait
    //gstate = high
    //while high
        //wait
    //gstate = done

    //delta time = g_start_time - g_end_time

    // YOUR CODE HERE

}*/

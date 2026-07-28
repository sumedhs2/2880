/*
 * button.c
 *
 *  Created on: Jul 18, 2016
 *      Author: Eric Middleton, Zhao Zhang, Chad Nelson, & Zachary Glanz.
 *
 *  @edit: Lindsey Sleeth and Sam Stifter on 02/04/2019
 *  @edit: Phillip Jones 05/30/2019: Merged Spring 2019 version with Fall 2018
 *  @edit: Diane Rover 02/01/20: Corrected comments about ordering of switches for new LCD board and added busy-wait on PRGPIO
 */

#define MIN(x,y) (((x) < (y)) ? (x): (y))

//The buttons are on PORTE 3:0
// GPIO_PORTE_DATA_R -- Name of the memory mapped register for GPIO Port E,
// which is connected to the push buttons
#include "button.h"
#define BIT0		0x01
#define BIT1		0x02
#define BIT2		0x04
#define BIT3		0x08
#define BIT4		0x10
#define BIT5		0x20
#define BIT6		0x40
#define BIT7		0x80

#define BUTTON_PORT		GPIO_PORTE_DATA_R



/**
 * Initialize PORTE and configure bits 0-3 to be used as inputs for the buttons.
 */
void button_init() {
	static uint8_t initialized = 0;

	//Check if already initialized
	if(initialized){
		return;
	}

	// delete warning after implementing
	#warning "Unimplemented function: void button_init()"

	// Reading: To initialize and configure GPIO PORTE, visit pg. 656 in the
	// Tiva datasheet.

	// Follow steps in 10.3 for initialization and configuration. Some steps
	// have been outlined below.

	// Ignore all other steps in initialization and configuration that are not
	// listed below. You will learn more about additional steps in a later lab.

	// 1) Turn on PORTE system clock, do not modify other clock enables
	//SYSCTL_RCGCGPIO_R |=
	// You may need to add a delay here of several clock cycles for the clock to start, e.g., execute a simple dummy assignment statement, such as "long delay = SYSCTL_RCGCGPIO_R".
  // Instead, use the PRGPIO register and busy-wait on the peripheral ready bit for PORTE.
  // while ((SYSCTL_PRGPIO_R & 0x??) == 0) {};
	// 2) Set the buttons as inputs, do not modify other PORTE wires
	// GPIO_PORTE_DIR_R &=

	// 3) Enable digital functionality for button inputs,
	//    do not modify other PORTE enables
	// GPIO_PORTE_DEN_R |=
	SYSCTL_RCGCGPIO_R |= BIT4;
	GPIO_PORTE_DIR_R &= ~(BIT6 - 1); 
	GPIO_PORTE_DEN_R |= (BIT6 - 1);


	initialized = 1;
}

uint8_t button_checkButtons() {
	return (~BUTTON_PORT) & (BIT6 - 1); 
}

/**
 * Returns the position of the rightmost button being pushed.
 * @return the position of the rightmost button being pushed. 1 is the leftmost button, 4 is the rightmost button.  0 indicates no button being pressed
 */
uint8_t button_getButton() {

    uint8_t button = 0;
    if(!((GPIO_PORTE_DATA_R)&1)){
        button = 1;
    }

    if (!((GPIO_PORTE_DATA_R >> 1)&1)){
        button = 2;
    }

    if (!((GPIO_PORTE_DATA_R >> 2)&1)){
        button = 3;
    }

    if (!((GPIO_PORTE_DATA_R >> 3)&1)){
        button = 4;
    }
    return button;
}



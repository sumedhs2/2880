# CPRE 2880: CyBot embedded systems

My Iowa State embedded systems coursework culminated in a team project on the TM4C123-based CyBot. The firmware coordinates the drive base, servo, and range sensors. A Python interface gives an operator a way to send commands and inspect scan results.

## Final project

- [Firmware entry point](Final/main.c) initializes the peripherals and runs the robot.
- [Driving logic](Final/AutoDrive.c) uses the movement and sensor routines. The [scan code](Final/scan.c) combines servo positioning with range measurements.
- [Python interface](Final/cybotcatguiwithmov.py) and [simulated server](Final/cybotserver.py) cover the operator interface and desktop testing.

The earlier [UART](Lab5/) and [interrupt](Lab6/) labs build toward the final firmware. The [LD2410B experiment](Project-LD2410BTest/ld2410.cpp) is a separate sensor investigation.

The firmware targets the course CyBot and its Code Composer Studio environment. Start with the final project source when tracing how a command reaches the robot.

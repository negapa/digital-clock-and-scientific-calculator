# Digital clock and scientific calculator

Two programs for the ATmega16 microcontroller, written in C with CodeVisionAVR and simulated in Proteus 8. Both show
their output on an LM016L 16x2 LCD. They were made for a Microprocessor Laboratory course.


## Digital clock
It shows the time, the date with the weekday, and has an alarm. Everything is set with two buttons.


- Time as hh:mm:ss, in the 24 hour or the 12 hour format (AM and PM)
- Date and weekday, with the months and the leap years
- One alarm that rings for a minute, with a message on the LCD and a beep on PB0

| Button | Pin |Action |
|---|---|---|
| MODE | INT0 (PD2) | Goes through the settings: hours, minutes, day, month, year, alarm hours, alarm minutes, 12 or 24 hour format, and back to the clock. |
| ADJUST | INT1 (PD3) | Adds one to the setting that is shown. On the clock itself it turns the alarm on or off. |

While the alarm rings, any button stops it. Setting the alarm time turns the alarm on. At start the clock starts at
00:00:00 on 01/01/2025, with the alarm at 07:00 and turned off.

How it works:
- Timer1 interrupts once every second (8 MHz divided by 256 is 31250 counts, so `OCR1A` is 31249). The interrupt only adds one to a counter.
- The main loop adds the counted seconds to the time and carries into the minutes, the hours and the date, and checks the alarm. So the time stays right while the buttons are handled.
- The buttons use the external interrupts on the falling edge. The interrupt sets a flag and the main loop handles it, then waits 200 ms so the bouncing of the button is not counted.
- The weekday is calculated from the date with Zeller's congruence.

## Scientific calculator
A scientific calculator.


| | | | | | |
|---|---|---|---|---|---|
| O | 7 | 8 | 9 | x | / |
| ^ | 4 | 5 | 6 | - | MRC |
| % | 1 | 2 | 3 | + | M- |
| r | 0 | . | = | + | M+ |

- `O` clears everything, `r` is the square root and `^` is the power.
- `M+` and `M-` add or remove the number from the memory, `MRC` writes the memory number. Pressing `MRC` twice clears the memory.
- The operations are done from left to right.

## Scientific:
The `%` key is **SHIFT**. Press it, then another key for its second function:
| Key | Function | Key | Function |
|---|---|---|---|
| 7 | sin | 1 | 1/x |
| 8 | cos | 2 | n! |
| 9 | tan | 3 | pi |
| 4 | log | 0 | e |
| 5 | ln | . | change the sign |
| 6 | x squared | | |

Division by zero, the square root of a negative number, and the like show `Error`.

How it works:
- The keypad is scanned by setting one row at a time low on PORTC and reading the columns on PIND. The program waits until the key is released.
- The number being typed is kept as text, and it is turned into a float when an operator is pressed.
- The calculation is done by `sum`, `sub`, `mul`, `div`, `power` and `radical`. `calculate` picks the one for the operator.

## Circuit
- The LCD on PORTA: RS on PA0, RW on PA1, E on PA2, data on PA4 to PA7
- Clock: two buttons on PD2 and PD3 with pull-up resistors, so the pin goes low when a button is pressed. A buzzer or an LED on PB0 for the alarm is optional.
- Calculator: the keypad rows on PC0 to PC3 and the columns on PD0 to PD5
- The ATmega16 at 8 MHz

The circuit of the clock in Proteus:

![Circuit of the clock in Proteus](images/clock-circuit.png)

The first lab version of the clock running in Proteus, at the start and showing the time (not the final program):

![The lab clock at the start](images/clock-lab-start.png)

![The lab clock showing the time](images/clock-lab-time.png)

## Running them
1. Open `digital-clock.prj` or `scientific-calculator.prj` in CodeVisionAVR and build it.
2. Open their `.pdsprj` file in Proteus, double-click the ATmega16 and choose the new `.hex` file (from previous build) as its program.
3. Run the simulation.

## Tools
C, CodeVisionAVR 3.14, Proteus 8 Professional

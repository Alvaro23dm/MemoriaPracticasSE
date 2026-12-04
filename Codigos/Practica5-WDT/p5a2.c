/*
 * Práctica 5 (WDT) - Apartado 2: periodo entre flancos de ~1 s (1024 ms)
 *
 * Resumen:
 *  - Reloj: Fosc = 119.808 MHz (Fcy = 59.904 MHz) a partir del cristal de 7.3728 MHz.
 *  - Pin de salida digital: RB8 (pin 8 del puerto B).
 *  - WDT activado por software (FWDTEN = OFF, RCONbits.SWDTEN = 1), alimentado por LPRC (~32 kHz).
 *  - Escalado: WDTPRE = PR32 (1:32 -> 1 ms) y WDTPOST = PS1024 (1:1024) -> ~1024 ms (~1 s) entre flancos
 *    (alternativamente, PR128 + PS256 produce el mismo periodo nominal).
 *  - En el bucle infinito entra en Sleep(), despierta por time-out del WDT y conmuta RB8.
 */

// DSPIC33EP512GM604 Configuration Bit Settings

// 'C' source line config statements

// FICD
#pragma config ICS = PGD1               // Comunicación con el depurador por PGEC1 y PGED1
#pragma config JTAGEN = OFF             // JTAG desactivado

// FPOR
#pragma config BOREN = ON               // Reset por bajada de tensión activado
#pragma config ALTI2C1 = OFF            // I2C1 en los pines SDA1/SCL1
#pragma config ALTI2C2 = OFF            // I2C2 en los pines SDA2/SCL2
#pragma config WDTWIN = WIN25           // Ventana del watchdog (no se usa con WINDIS = OFF)

// FWDT
#pragma config WDTPOST = PS1024         // Postescalado del WDT: 1:1024 (1 ms * 1024 = 1024 ms ~ 1 s)
#pragma config WDTPRE = PR32            // Preescalado del WDT: 1:32 (32 kHz / 32 = 1 kHz -> 1 ms)
#pragma config PLLKEN = ON              // El cambio de reloj espera a que la PLL esté enganchada
#pragma config WINDIS = OFF             // Watchdog en modo normal (sin ventana)
#pragma config FWDTEN = OFF             // Watchdog controlado por software (RCONbits.SWDTEN)

// FOSC
#pragma config POSCMD = XT              // Oscilador primario: cristal en modo XT
#pragma config OSCIOFNC = OFF           // Función del pin OSC2
#pragma config IOL1WAY = ON             // Los pines remapeables solo se pueden configurar una vez
#pragma config FCKSM = CSECMD           // Cambio de reloj permitido, monitor de fallos desactivado

// FOSCSEL
#pragma config FNOSC = PRI              // Arranca con el oscilador primario (el cristal)
#pragma config PWMLOCK = OFF            // Registros del PWM sin clave de bloqueo
#pragma config IESO = ON                // Arranca con el FRC y luego cambia al oscilador elegido

// FGS
#pragma config GWRP = OFF               // Memoria sin protección contra escritura
#pragma config GCP = OFF                // Memoria sin protección de código

// #pragma config statements should precede project file includes.
// Use project enums instead of #define for ON and OFF.

#include "xc.h"

/* ------------------------------------------------------------------------- */
/*  Reloj                                                                    */
/* ------------------------------------------------------------------------- */

void init_clock_signal(void)
{
    RCONbits.SWDTEN = 0; // Mantiene el WDT desactivado durante la configuración

    // El chip es de temperatura industrial (-40ºC a 85ºC): como máximo 70 MIPS
    // (Fosc = 140 MHz). Se usa una configuración conservadora.

    // Fosc = Fin*M/(N1*N2) y Fcy = Fosc/2
    // Fosc = 7.3728*65/(2*2) = 119.808 MHz
    // Fcy = Fosc/2 = 59.904 MHz

    PLLFBDbits.PLLDIV = 63; // M = PLLDIV + 2 = 65  ->  PLLDIV = 63
    CLKDIVbits.PLLPOST = 0; // N2 = 2
    CLKDIVbits.PLLPRE = 0;  // N1 = 2

    // Cambio de reloj para usar la PLL
    __builtin_write_OSCCONH(0x03); // Pide el oscilador primario con PLL
    __builtin_write_OSCCONL(0x01); // Empieza el cambio

    while (OSCCONbits.COSC != 0b011); // Espera a que el cambio se haga
    while (OSCCONbits.LOCK != 1) {};  // Espera a que la PLL esté enganchada
}

/* ------------------------------------------------------------------------- */
/*  Puertos                                                                  */
/* ------------------------------------------------------------------------- */

void init_ports(void)
{
    ANSELBbits.ANSB8 = 0; // RB8 como pin digital (por defecto tras reset es analógico)
    TRISBbits.TRISB8 = 0; // RB8 como salida
    LATBbits.LATB8 = 0;   // Estado inicial a nivel bajo
}

/* ------------------------------------------------------------------------- */
/*  Watchdog Timer (WDT)                                                     */
/* ------------------------------------------------------------------------- */

void init_wdt(void)
{
    RCONbits.WDTO = 0;   // Limpia el flag de time-out previo del WDT
    RCONbits.SLEEP = 0;  // Limpia el flag de salida de Sleep previo
    RCONbits.SWDTEN = 1; // Activa el WDT por software
}

/* ------------------------------------------------------------------------- */
/*  main                                                                     */
/* ------------------------------------------------------------------------- */

int main(void)
{
    init_clock_signal();
    init_ports();
    init_wdt();

    while (1)
    {
        Sleep();                          // Entra en modo Sleep (PWRSAV #0); limpia el contador del WDT automáticamente
        RCONbits.SLEEP = 0;               // Limpia el flag de salida de Sleep (recomendado en el datasheet)
        RCONbits.WDTO = 0;                // Limpia el flag de time-out del WDT
        LATBbits.LATB8 = !LATBbits.LATB8; // Conmuta el estado del pin RB8
    }

    return 0;
}

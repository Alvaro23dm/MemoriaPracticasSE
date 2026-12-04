/*
 * Ejercicios AuK (microkernel) - Ejercicio 1
 *
 * Resumen:
 *  - P1 (prioridad 2): se activa cada 200 ms, cambia 500 veces el pin RB8 y se bloquea hasta la siguiente activación.
 *  - P2 (prioridad 1, menor): cambia el pin RB7 de forma indefinida.
 *  - Reloj: 119.808 MHz (Fcy = 59.904 MHz). El planificador de AuK se activa cada 20 ms (1 tic).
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
#pragma config WDTWIN = WIN25           // Ventana del watchdog (no se usa)

// FWDT
#pragma config WDTPOST = PS1024         // Postescalado del watchdog (no se usa)
#pragma config WDTPRE = PR32            // Preescalado del watchdog (no se usa)
#pragma config PLLKEN = ON              // El cambio de reloj espera a que la PLL esté enganchada
#pragma config WINDIS = OFF             // Watchdog sin ventana (no se usa)
#pragma config FWDTEN = OFF             // Watchdog desactivado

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
#include "AuK.h"

/* ------------------------------------------------------------------------- */
/*  Reloj                                                                   */
/* ------------------------------------------------------------------------- */

void init_clock_signal(void)
{
    RCONbits.SWDTEN = 0; // Desactiva el watchdog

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
/*  Pines                                                                   */
/* ------------------------------------------------------------------------- */

void init_ports(void)
{
    ANSELBbits.ANSB7 = 0;            // RB7 y RB8 digitales (RB8 es analógico por defecto)
    ANSELBbits.ANSB8 = 0;
    TRISBbits.TRISB7 = 0;            // RB7 y RB8 como salida
    TRISBbits.TRISB8 = 0;
}


/* ------------------------------------------------------------------------- */
/*  Procesos                                                                */
/* ------------------------------------------------------------------------- */

void P1(void)
{
    unsigned long hora_despertar = clock();   // Instante de la próxima activación, en tics
    int x;

    while (1) {
        for (x = 0; x < 500; x++) {
            LATBbits.LATB8 ^= 1;              // Cambia el estado de RB8
        }
        hora_despertar += 10;                 // 200 ms / 20 ms por tic = 10 tics
        delay_until(hora_despertar);          // Se bloquea hasta la siguiente activación
    }
}

void P2(void)
{
    while (1) {
        LATBbits.LATB7 ^= 1;                  // Cambia el estado de RB7
    }
}


/* ------------------------------------------------------------------------- */
/*  main                                                                    */
/* ------------------------------------------------------------------------- */

int main(void) {
    init_clock_signal();
    init_ports();

    init_AuK(59.904E6, 0.02);                 // Fcy en Hz y periodo del planificador en s

    // Mayor número = mayor prioridad. La memoria es la pila del proceso, en palabras.
    create_task(__builtin_tblpage(P1), __builtin_tbloffset(P1), 200, 2);
    create_task(__builtin_tblpage(P2), __builtin_tbloffset(P2), 200, 1);

    start_AuK();                              // Arranca el microkernel; no vuelve
    while (1) {}
    return 0;
}

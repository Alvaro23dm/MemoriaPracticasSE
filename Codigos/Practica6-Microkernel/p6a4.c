/*
 * Ejercicios AuK (microkernel) - Ejercicio 4
 *
 * Resumen:
 *  - Driver de recepción de la USART1 con una interrupción y un semáforo:
 *  - la interrupción avisa (signal) y el proceso que pide el carácter se bloquea (wait_within_driver).
 *  - El proceso P_rx cambia RB8 si recibe '1' (ASCII 49), RB7 si recibe '2' (ASCII 50) e ignora el resto.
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
#include <libpic30.h> // Para __delay32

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
/*  USART1                                                                  */
/* ------------------------------------------------------------------------- */

void init_uart1(void)
{
    /* Pines de la UART1 */

    /* RX en RPI44 (RB12) */
    RPINR18bits.U1RXR = 0b0101100;  // RPI44 = 44
    TRISBbits.TRISB12 = 1;          // Entrada

    /* TX en RP43 (RB11) */
    RPOR4bits.RP43R = 0b000001;     // Código 1 = U1TX
    TRISBbits.TRISB11 = 0;          // Salida


    /* Configuración de la UART: 9600 baudios, 8N1 */
    U1MODEbits.USIDL = 0;           // Sigue funcionando en modo Idle
    U1MODEbits.IREN = 0;            // Sin IrDA
    U1MODEbits.UEN = 0b00;          // Solo se usan los pines TX y RX
    U1MODEbits.WAKE = 0;            // Sin despertar por la línea RX
    U1MODEbits.LPBACK = 0;          // Sin bucle interno
    U1MODEbits.ABAUD = 0;           // Sin autodetección de baudios
    U1MODEbits.URXINV = 0;          // RX en reposo a '1'
    U1MODEbits.BRGH = 0;            // 16 ciclos de reloj por bit
    U1MODEbits.PDSEL = 0b00;        // 8 bits de datos, sin paridad
    U1MODEbits.STSEL = 0;           // 1 bit de stop

    U1STAbits.URXISEL = 0b00;       // Interrupción de RX con cada carácter recibido

    // U1BRG = Fcy/(16*baudios) - 1 = 59904000/(16*9600) - 1 = 389
    U1BRG = 389;

    U1MODEbits.UARTEN = 1;          // Activa la UART
    U1STAbits.UTXEN = 1;            // Activa la transmisión (siempre después de UARTEN)

    /* Hay que esperar un tiempo de bit para que el receptor detecte el bit de start.
       A 9600 baudios es aproximadamente 104 us. */
    __delay32(5710);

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
/*  Driver de recepción de la USART1                                        */
/* ------------------------------------------------------------------------- */

Tsemaphore sem_rx;                   // La interrupción avisa al driver con este semáforo

void init_driver_uart1(void)
{
    init_semaphore(&sem_rx, 0);      // Contador a 0: el driver se bloquea hasta que llegue un carácter
    IPC2bits.U1RXIP = 4;             // Prioridad menor que 7 (la usa AuK para su planificador)
    IFS0bits.U1RXIF = 0;
    IEC0bits.U1RXIE = 0;             // Desactivada: la activa wait_within_driver cuando hace falta
}

// Devuelve el siguiente carácter recibido. Si no hay ninguno, el proceso se bloquea.
char driver_uart1_getc(void)
{
    if (U1STAbits.OERR) {            // Si el buffer se desbordó, la UART deja de recibir
        U1STAbits.OERR = 0;          // hasta que se borra este error
    }

    while (!U1STAbits.URXDA) {       // Mientras no haya un carácter recibido:
        // Activa la interrupción de recepción (bit 11 de IEC0) y bloquea al proceso
        wait_within_driver(&sem_rx, (int *)&IEC0, 11);
    }
    return U1RXREG;                  // Leer U1RXREG saca el carácter del buffer
}

void __attribute__((interrupt(no_auto_psv))) _U1RXInterrupt(void)
{
    IFS0bits.U1RXIF = 0;             // Borra el aviso
    IEC0bits.U1RXIE = 0;             // Se desactiva hasta que el driver vuelva a pedir un carácter
    signal(&sem_rx);                 // Despierta al proceso bloqueado (signal no bloquea)
}


/* ------------------------------------------------------------------------- */
/*  Proceso                                                                 */
/* ------------------------------------------------------------------------- */

void P_rx(void)
{
    char c;

    while (1) {
        c = driver_uart1_getc();     // Se bloquea hasta recibir un carácter

        if (c == '1') {              // ASCII 49
            LATBbits.LATB8 ^= 1;
        } else if (c == '2') {       // ASCII 50
            LATBbits.LATB7 ^= 1;
        }
        // Cualquier otro carácter se ignora
    }
}


/* ------------------------------------------------------------------------- */
/*  main                                                                    */
/* ------------------------------------------------------------------------- */

int main(void) {
    init_clock_signal();
    init_ports();
    init_uart1();
    init_driver_uart1();

    init_AuK(59.904E6, 0.02);
    create_task(__builtin_tblpage(P_rx), __builtin_tbloffset(P_rx), 200, 1);

    start_AuK();                              // Arranca el microkernel; no vuelve
    while (1) {}
    return 0;
}

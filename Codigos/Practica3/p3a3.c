/*
 * Práctica 3 (USART) - Apartado 3: escribir de 0 a 9 con un periodo de 1 s
 *
 * Resumen:
 *  - Un timer (Timer4 + Timer5, 32 bits) interrumpe cada segundo.
 *  - En cada interrupción se envía un carácter, de '0' a '9' y vuelta a empezar.
 *  - Reloj: 119.808 MHz (Fcy = 59.904 MHz) a partir del cristal de 7.3728 MHz.
 *  - USART1: 9600 baudios, 8 bits, sin paridad, 1 bit de stop.
 *  - Pines: RX = RPI44 (RB12), TX = RP43 (RB11).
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
/*  Envío de un carácter                                                    */
/* ------------------------------------------------------------------------- */

void uart1_putc(char c)
{
    while (U1STAbits.UTXBF);        // Espera si el buffer de transmisión está lleno
    U1TXREG = c;                    // Envía el carácter
}

/* ------------------------------------------------------------------------- */
/*  Timer4/5: avisa cada segundo                                            */
/* ------------------------------------------------------------------------- */

void init_t45(void)
{
    // 1 s = 59904000 ciclos. Un timer de 16 bits no llega, así que se unen Timer4 y Timer5
    // en uno de 32 bits.
    // Con prescaler 1:256: 59904000 / 256 = 234000 cuentas, y PR = 234000 - 1 = 233999 = 0x0003920F.
    T4CONbits.TON = 0;               // Parado mientras se configura
    T4CONbits.TGATE = 0;
    T4CONbits.TCS = 0;               // Reloj interno (Fcy)
    T4CONbits.TCKPS = 0b11;          // Prescaler 1:256
    T4CONbits.T32 = 1;               // Timer4 y Timer5 forman un timer de 32 bits

    PR5 = 0x0003;                    // Parte alta del periodo
    PR4 = 0x920F;                    // Parte baja del periodo

    // En 32 bits se usa la interrupción de Timer5
    IPC7bits.T5IP = 4;               // Prioridad (de 1 a 7; 0 la desactiva)
    IFS1bits.T5IF = 0;               // Borra el aviso antes de activar la interrupción
    IEC1bits.T5IE = 1;
    T4CONbits.TON = 1;               // Arranca el timer
}

char c = '0';                        // Siguiente carácter a enviar (solo lo usa la interrupción)

void __attribute__((interrupt(no_auto_psv))) _T5Interrupt(void)
{
    uart1_putc(c);                   // Envía un carácter por segundo
    c++;
    if (c > '9') {                   // Después del '9' vuelve al '0'
        c = '0';
    }
    IFS1bits.T5IF = 0;               // Borra el aviso
}

/* ------------------------------------------------------------------------- */
/*  main                                                                    */
/* ------------------------------------------------------------------------- */

int main(void) {
    init_clock_signal();
    init_uart1();
    init_t45();

    while (1) {}                     // Todo el trabajo lo hace la interrupción
    return 0;
}

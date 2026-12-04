/*
* File: p5_filosofos_v5.c
* Author: alumno
*
* Problema de los filósofos (enunciado v5) con AuK.
*
* Cada filósofo repite, en este orden:
*     pensar -> coger tenedores -> comer -> dormir
* Tras cada actividad emite una traza y se bloquea 10 ticks
* (delay_until(clock() + 10)). Los tenedores se sueltan al EMPEZAR a dormir.
*
* ---------------------------------------------------------------------------
* Solución: un mutex + un semáforo privado por filósofo
*
*   estado[i] : PENSANDO (sin tenedores: piensa o duerme),
*               HAMBRIENTO (los ha pedido y espera),
*               CON_TENEDORES (los tiene: desde que los coge hasta que
*                              empieza a dormir, incluye "coger" y "comer").
*   hora[i]   : instante (clock()) en que i se puso hambriento.
*   m         : mutex que protege estado[] y hora[].
*   sem_fil[i]: semáforo del filósofo i, inicializado a 0. Vale 1 solo cuando
*               se le ha concedido permiso para comer y aún no lo ha usado.
*   sem_print : semáforo a 1 que protege printf (no es reentrante).
*
*   test(i) decide si i puede comer. Si puede, pone estado[i] = CON_TENEDORES
*   y hace signal(sem_fil[i]). Se llama con el mutex cogido:
*     - cuando i se pone hambriento, y
*     - cuando un vecino suelta los tenedores (se prueba a los dos vecinos).
*
* Cómo se evita el INTERBLOQUEO:
*   Los dos tenedores se obtienen a la vez (bajo el mutex) o no se obtiene
*   ninguno: nunca se retiene uno esperando el otro (no hay "retener y
*   esperar"). Además nadie hace wait() con el mutex cogido.
*
* Cómo se evita la INANICIÓN:
*   i solo come si ningún vecino hambriento lleva esperando más que él
*   (desempate por número de filósofo). Dos filósofos no pueden aliarse
*   contra el del medio: el que lleva más tiempo hambriento tiene preferencia
*   y, como los vecinos que comen lo avisan al soltar los tenedores, acaba
*   comiendo.
* ---------------------------------------------------------------------------
*
* Base: p5a1.c (reloj, bits de configuración y arranque de AuK) y la UART1
* de la práctica 3 (TX en RP43/RB11, 9600 baudios) para que printf salga
* por la UART1.
*/


#include "xc.h"
#include <libpic30.h> // __delay32 y __C30_UART
#include <stdio.h>    // printf

#include "AuK.h"
#include "AuK_config.h"
#include "AuK_structures.h"


// FICD
#pragma config ICS = PGD1 // Comunicación con el depurador por PGEC1 y PGED1
#pragma config JTAGEN = OFF // JTAG desactivado

// FPOR
#pragma config BOREN = ON // Reset por bajada de tensión activado
#pragma config ALTI2C1 = OFF // I2C1 en los pines SDA1/SCL1
#pragma config ALTI2C2 = OFF // I2C2 en los pines SDA2/SCL2
#pragma config WDTWIN = WIN25 // Ventana del watchdog (no se usa)

// FWDT
#pragma config WDTPOST = PS1024 // Postescalado del watchdog (no se usa)
#pragma config WDTPRE = PR32 // Preescalado del watchdog (no se usa)
#pragma config PLLKEN = ON // El cambio de reloj espera a que la PLL esté enganchada
#pragma config WINDIS = OFF // Watchdog sin ventana (no se usa)
#pragma config FWDTEN = OFF // Watchdog desactivado

// FOSC
#pragma config POSCMD = XT // Oscilador primario: cristal en modo XT
#pragma config OSCIOFNC = OFF // Función del pin OSC2
#pragma config IOL1WAY = ON // Los pines remapeables solo se pueden configurar una vez
#pragma config FCKSM = CSECMD // Cambio de reloj permitido, monitor de fallos desactivado

// FOSCSEL
#pragma config FNOSC = PRI // Arranca con el oscilador primario (el cristal)
#pragma config PWMLOCK = OFF // Registros del PWM sin clave de bloqueo
#pragma config IESO = ON // Arranca con el FRC y luego cambia al oscilador elegido

// FGS
#pragma config GWRP = OFF // Memoria sin protección contra escritura
#pragma config GCP = OFF // Memoria sin protección de código


#define N_FIL        5   // Número de filósofos (y de tenedores)
#define PAUSA_TICS   10  // 10 ticks de 20 ms = 200 ms
#define PRIORIDAD    1   // Misma prioridad para todos (y para el mutex)
#define PILA_PALABRAS 300 // Pila de cada filósofo (printf consume bastante)

/* Estados de un filósofo */
#define PENSANDO       0 // Sin tenedores (piensa o duerme)
#define HAMBRIENTO     1 // Ha pedido los tenedores y espera
#define CON_TENEDORES  2 // Los tiene (coger y comer)

/* Datos compartidos, protegidos por el mutex m */
int estado[N_FIL];
unsigned long hora[N_FIL];

Tmutex m;                    // Protege estado[] y hora[]
Tsemaphore sem_fil[N_FIL];   // Un semáforo privado por filósofo (0 o 1)
Tsemaphore sem_print;        // Protege printf


void init_clock_signal(void)
{
RCONbits.SWDTEN = 0; // Desactiva el watchdog

// El chip es de temperatura industrial (-40ºC a 85ºC): como máximo 70 MIPS
// (Fosc = 140 MHz). Se usa una configuración conservadora.

// Fosc = Fin*M/(N1*N2) y Fcy = Fosc/2
// Fosc = 7.3728*65/(2*2) = 119.808 MHz
// Fcy = Fosc/2 = 59.904 MHz

PLLFBDbits.PLLDIV = 63; // M = PLLDIV + 2 = 65 -> PLLDIV = 63
CLKDIVbits.PLLPOST = 0; // N2 = 2
CLKDIVbits.PLLPRE = 0; // N1 = 2

// Cambio de reloj para usar la PLL
__builtin_write_OSCCONH(0x03); // Pide el oscilador primario con PLL
__builtin_write_OSCCONL(0x01); // Empieza el cambio

while (OSCCONbits.COSC != 0b011); // Espera a que el cambio se haga
while (OSCCONbits.LOCK != 1) {}; // Espera a que la PLL esté enganchada
}

void init_uart1(void)
{
/* Pines de la UART1, igual que en la práctica 3 */
RPINR18bits.U1RXR = 0b0101100; // RX en RPI44
TRISBbits.TRISB12 = 1;

RPOR4bits.RP43R = 0b000001;    // TX en RP43
TRISBbits.TRISB11 = 0;

/* 8 bits, sin paridad, 1 bit de parada, 9600 baudios */
U1MODEbits.USIDL = 0;
U1MODEbits.IREN = 0;
U1MODEbits.UEN = 0b00;
U1MODEbits.WAKE = 0;
U1MODEbits.LPBACK = 0;
U1MODEbits.ABAUD = 0;
U1MODEbits.URXINV = 0;
U1MODEbits.BRGH = 0;
U1MODEbits.PDSEL = 0b00;
U1MODEbits.STSEL = 0;

U1BRG = 389; // Fcy/(16*9600) - 1

U1MODEbits.UARTEN = 1;
U1STAbits.UTXEN = 1;

/* Espera de un bit (104 us a 9600 baudios) para que el receptor detecte
 * el bit de inicio */
__delay32(5710);

__C30_UART = 1; // Redirige la salida de printf a la UART1
}


/* Vecinos de i en la mesa */
int izq(int i) { return (i + N_FIL - 1) % N_FIL; }
int der(int i) { return (i + 1) % N_FIL; }

/* Traza protegida con el semáforo sem_print (printf no es reentrante) */
void traza(int i, const char *actividad)
{
wait(&sem_print);
printf("Filosofo %d: %s\r\n", i + 1, actividad);
signal(&sem_print);
}

/* Pausa entre actividades */
void pausa(void)
{
delay_until(clock() + PAUSA_TICS);
}

/* Devuelve TRUE si el vecino v está hambriento y lleva esperando más que i
 * (en empate de hora, tiene preferencia el de número menor). */
int espera_mas_que(int v, int i)
{
if (estado[v] != HAMBRIENTO)
return FALSE;
if (hora[v] < hora[i])
return TRUE;
if (hora[v] == hora[i] && v < i)
return TRUE;
return FALSE;
}

/* Decide si el filósofo i puede comer. Si puede, le concede los tenedores y
 * lo despierta (o le deja el permiso guardado si aún no se ha bloqueado).
 * Debe llamarse con el mutex m cogido. */
void test(int i)
{
if (estado[i] == HAMBRIENTO
&& estado[izq(i)] != CON_TENEDORES
&& estado[der(i)] != CON_TENEDORES
&& !espera_mas_que(izq(i), i)
&& !espera_mas_que(der(i), i))
{
estado[i] = CON_TENEDORES;
signal(&sem_fil[i]);
}
}

/* Coger los dos tenedores (bloquea hasta conseguirlos) */
void coger_tenedores(int i)
{
mutex_lock(&m);
estado[i] = HAMBRIENTO;
hora[i] = clock();
test(i);           // Si puede, se concede el permiso a sí mismo
mutex_unlock(&m);

wait(&sem_fil[i]); // Si no había permiso, se bloquea aquí (sin el mutex)
}

/* Soltar los tenedores y avisar a los vecinos que puedan comer */
void soltar_tenedores(int i)
{
mutex_lock(&m);
estado[i] = PENSANDO;
test(izq(i));
test(der(i));
mutex_unlock(&m);
}


/* Código de los cinco filósofos. El identificador de filósofo es el de la
 * tarea (0 a 4), porque son las cinco primeras tareas creadas. */
void filosofo(void)
{
int i = give_me_my_id();

while (1)
{
traza(i, "piensa");
pausa();

coger_tenedores(i);
traza(i, "coge los tenedores");
pausa();

traza(i, "come");
pausa();

soltar_tenedores(i);      // Se sueltan al empezar a dormir
traza(i, "duerme");
pausa();
}
}


int main(void) {

int x;

init_clock_signal();
init_uart1();

init_AuK(59.904E6, 0.02); // Planificador cada 20 ms

mutex_init(&m, PRIORIDAD);
init_semaphore(&sem_print, 1);
for (x = 0; x < N_FIL; x++)
{
init_semaphore(&sem_fil[x], 0);
estado[x] = PENSANDO;
hora[x] = 0;
}

/* Cinco tareas con el mismo código y la misma prioridad. Deben ser las
 * primeras en crearse para que sus identificadores sean 0 a 4. */
for (x = 0; x < N_FIL; x++)
{
create_task(__builtin_tblpage(filosofo), __builtin_tbloffset(filosofo),
PILA_PALABRAS, PRIORIDAD);
}

start_AuK();
Sleep();

return 0;
}

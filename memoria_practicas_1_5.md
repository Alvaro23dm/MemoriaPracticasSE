# Memoria de Prácticas: Sistemas Empotrados

**Autores:** Álvaro Domínguez Martín, Rubén Serrano Cabello, Fátima Zahraa Akbarov Akbarova  
**Asignatura:** Sistemas Empotrados  

---

## Índice

1. [Práctica 1: Entrada-salida](#práctica-1-entrada-salida)
2. [Práctica 2: Timers](#práctica-2-timers)
3. [Práctica 3: USART](#práctica-3-usart)
4. [Práctica 4: Convertidor Analógico-Digital (CAD)](#práctica-4-convertidor-analógico-digital-cad)
5. [Práctica 5: Watchdog Timer (WDT) y bajo consumo](#práctica-5-watchdog-timer-wdt-y-bajo-consumo)

---

## Práctica 1: Entrada-salida

### Bits de configuración base (`#pragma config`)

Los bits de configuración (*Configuration Bits*) se graban en la memoria Flash del microcontrolador antes de `#include "xc.h"` y determinan el arranque del oscilador, las protecciones y el depurador. Destacan:

- `POSCMD = XT` y `FNOSC = PRI`: seleccionan el oscilador primario con cristal de cuarzo en modo XT desde el arranque.
- `FCKSM = CSDCMD`: deshabilita la conmutación de reloj (*Clock Switching*) y el monitor de fallos (*Fail-Safe Clock Monitor*) en el Apartado 1.
- `FWDTEN = OFF`: permite activar o desactivar el *Watchdog Timer* por software mediante `RCONbits.SWDTEN`.
- `ICS = PGD1` y `JTAGEN = OFF`: asignan el canal de depuración a `PGEC1`/`PGED1` y liberan los pines JTAG.

```c
// FICD
#pragma config ICS = PGD1               // ICD Communication Channel Select bits (Communicate on PGEC1 and PGED1)
#pragma config JTAGEN = OFF             // JTAG Enable bit (JTAG is disabled)

// FPOR
#pragma config BOREN = ON               // Brown-out Reset Enable bit (BOR is enabled)
#pragma config ALTI2C1 = OFF            // Alternate I2C1 pins (I2C1 mapped to SDA1/SCL1 pins)
#pragma config ALTI2C2 = OFF            // Alternate I2C2 pins (I2C2 mapped to SDA2/SCL2 pins)
#pragma config WDTWIN = WIN25           // Watchdog Window Select bits (WDT Window is 25% of WDT period)

// FWDT
#pragma config WDTPOST = PS32768        // Watchdog Timer Postscaler bits (1:32,768)
#pragma config WDTPRE = PR128           // Watchdog Timer Prescaler bit (1:128)
#pragma config PLLKEN = OFF             // PLL Lock Enable bit (Clock switch will not wait for the PLL lock signal.)
#pragma config WINDIS = OFF             // Watchdog Timer Window Enable bit (Watchdog Timer in Non-Window mode)
#pragma config FWDTEN = OFF             // Watchdog Timer Enable bit (Watchdog timer enabled/disabled by user software)

// FOSC
#pragma config POSCMD = XT              // Primary Oscillator Mode Select bits (XT Crystal Oscillator Mode)
#pragma config OSCIOFNC = OFF           // OSC2 Pin Function bit (OSC2 is clock output)
#pragma config IOL1WAY = OFF            // Peripheral pin select configuration (Allow multiple reconfigurations)
#pragma config FCKSM = CSDCMD           // Clock Switching Mode bits (Both Clock switching and Fail-safe Clock Monitor are disabled)

// FOSCSEL
#pragma config FNOSC = PRI              // Oscillator Source Selection (Primary Oscillator (XT, HS, EC))
#pragma config PWMLOCK = OFF            // PWM Lock Enable bit (PWM registers may be written without key sequence)
#pragma config IESO = OFF               // Two-speed Oscillator Start-up Enable bit (Start up with user-selected oscillator source)

// FGS
#pragma config GWRP = OFF               // General Segment Write-Protect bit (General Segment may be written)
#pragma config GCP = OFF                // General Segment Code-Protect bit (General Segment Code protect is Disabled)

#include "xc.h"
```

### Apartado 1: Oscilador primario ($7{,}3728\text{ MHz}$) y conmutación de `RB8`

#### Reloj, puertos y bucle principal

- **`init_clock_signal()`**: como el reloj primario ya arranca a la frecuencia del cristal gracias a `FNOSC = PRI`, únicamente desactiva por software el *Watchdog Timer* (`SWDTEN = 0`) para evitar reinicios inesperados.

```c
void init_clock_signal()
{
    RCONbits.SWDTEN = 0;
}
```

- **`init_ports()`**: configura el bit 8 del registro de dirección `TRISB` a `0` para fijar `RB8` como salida digital.

```c
void init_ports()
{
    TRISBbits.TRISB8 = 0;
}
```

- **`main()`**: inicializa el reloj y el puerto, y conmuta `RB8` de forma indefinida leyendo el valor del registro *latch* (`LATBbits.LATB8`) e invirtiéndolo.

```c
int main(void) 
{
    init_clock_signal();
    init_ports();

    while(1)
    {
        PORTBbits.RB8 = !LATBbits.LATB8;
    }
    
    return 0;
}
```

#### Resultados

Al ejecutar el programa a la frecuencia base del cristal ($F_{OSC} = 7{,}3728\text{ MHz}$, $F_{CY} = 3{,}6864\text{ MHz}$), el osciloscopio muestra una señal cuadrada continua en `RB8`.

<figure align="center">
  <img src="resources/Practica1/1-1.png" width="500">
  <figcaption><i>Figura 1: Señal cuadrada en RB8 medida en el osciloscopio trabajando a frecuencia de cristal.</i></figcaption>
</figure>
<figure align="center">
  <img src="resources/Practica1/1-2.png" width="500">
  <figcaption><i>Figura 2: Fuente de alimentación y consumo eléctrico en la práctica 1, apartado 1.</i></figcaption>
</figure>

### Apartado 2: Multiplicación de frecuencia con PLL ($F_{OSC} = 119{,}808\text{ MHz}$)

#### Cálculo de parámetros del PLL

Partiendo del cristal $F_{IN} = 7{,}3728\text{ MHz}$ y fijando por tanteo los divisores de entrada y salida del PLL en su valor mínimo (`PLLPRE = 0` $\rightarrow N_1 = 2$, `PLLPOST = 0` $\rightarrow N_2 = 2$), se despeja el multiplicador $M$:

$$F_{OSC} = F_{IN} \times \left( \frac{M}{N_1 \times N_2} \right)$$

$$119{,}808 = 7{,}3728 \times \left( \frac{M}{2 \times 2} \right) \implies M = \frac{119{,}808 \times 4}{7{,}3728} = 65$$

$$\text{PLLDIV} = M - 2 = 63$$

De este modo se obtiene $F_{OSC} = 119{,}808\text{ MHz}$ y $F_{CY} = F_{OSC}/2 = 59{,}904\text{ MHz}$ ($\approx 59{,}9\text{ MIPS} < 70\text{ MIPS}$).

#### Modificaciones respecto al Apartado 1

El resto de directivas `#pragma config`, la función `init_ports()` y `main()` son idénticos a los del Apartado 1. Únicamente cambian dos puntos:

1. **Habilitación del *Clock Switching***: en `#pragma config` debe sustituirse `CSDCMD` por `CSECMD` para permitir el cambio dinámico al oscilador primario con PLL.

```c
#pragma config FCKSM = CSECMD           // Clock Switching Mode bits (Clock switching is enabled, Fail-safe Clock Monitor is disabled)
```

2. **Configuración del PLL y secuencia de conmutación (`init_clock_signal`)**: amplía la función del Apartado 1. Tras programar `PLLDIV`, `PLLPOST` y `PLLPRE`, escribe las claves de desbloqueo en `OSCCONH` (`0x03`, oscilador primario con PLL) y `OSCCONL` (`0x01`, iniciar conmutación), esperando a que `OSCCONbits.COSC` confirme la fuente `0b011` y `OSCCONbits.LOCK` indique el enganche del PLL.

```c
void init_clock_signal(void)
{
    RCONbits.SWDTEN = 0; // Disable Watchdog Timer

    PLLFBDbits.PLLDIV = 63; // M = PLLDIV + 2 = 65 -> PLLDIV = 65 - 2 = 63
    CLKDIVbits.PLLPOST = 0; // N2 = 2 (Output/2)
    CLKDIVbits.PLLPRE = 0;  // N1 = 2 (Input/2)
    
    // clock switching to incorporate PLL
    __builtin_write_OSCCONH(0x03); // Initiate Clock Switch to Primary
    __builtin_write_OSCCONL(0x01); // Start clock switching

    while (OSCCONbits.COSC != 0b011); // Wait for Clock switch to occur
    while (OSCCONbits.LOCK != 1); // Wait for PLL to lock (If LOCK = 1 -> PLL start-up timer is satisfied)

}
```

#### Resultados

Con el PLL activo la frecuencia del sistema aumenta en un factor de $119{,}808 / 7{,}3728 = 16{,}25$, lo que se aprecia directamente en el osciloscopio mediante una señal cuadrada en `RB8` mucho más rápida (en el orden de los megahercios) y con niveles lógicos de $3{,}3\text{ V}$.

<figure align="center">
  <img src="resources/Practica1/2-2.png" width="500">
  <figcaption><i>Figura 3: Señal cuadrada en RB8 medida en el osciloscopio con el PLL activo.</i></figcaption>
</figure>

---

## Práctica 2: Timers

### Configuración base reutilizada

En ambos apartados, los bloques `#pragma config` (con `FCKSM = CSECMD`), `#include "xc.h"`, `init_clock_signal(void)` y `init_ports()` son exactamente iguales a los de la **Práctica 1, Apartado 2**, por lo que no se repiten.

### Apartado 1: Timer 1 (16 bits) cada $100\text{ ms}$

#### Cálculo de `PR1`

Con $F_{CY} = 59{,}904\text{ MHz}$ y el preescalado máximo de Timer 1 (`TCKPS = 0b11`, división $1:256$), la frecuencia de incremento del contador es:

$$f_{\text{tick}} = \frac{59{,}904 \times 10^6}{256} = 234\,000\text{ Hz}$$

Para un intervalo de $T = 100\text{ ms} = 0{,}1\text{ s}$:

$$N_{\text{cuentas}} = 234\,000 \times 0{,}1 = 23\,400\text{ cuentas}$$

Como $23\,400 \le 65\,535$ ($2^{16}-1$), el periodo cabe en un temporizador de 16 bits (`PR1 = 23400`).

#### Configuración de Timer 1 (`init_t1`)

Se desactiva `TGATE` (sin disparo externo), se elige reloj interno `TCS = 0` ($F_{CY}$), preescalado `1:256` (`TCKPS = 0b11`), parada en modo *Idle* (`TSIDL = 1`), se carga el periodo en `PR1`, se asigna prioridad máxima de interrupción (`T1IP = 7`), se limpia el flag `T1IF = 0`, se habilita `T1IE = 1` y se arranca el contador (`TON = 1`).

```c
void init_t1()
{
    TMR1 = 0; // Inicialización del contador del Timer 1
    T1CONbits.TSIDL = 1;
    T1CONbits.TGATE = 0;
    T1CONbits.TCS = 0;
    T1CONbits.TCKPS = 0b11;
    
    PR1 = 23400;
    
    IPC0bits.T1IP = 7;
    IFS0bits.T1IF = 0;
    IEC0bits.T1IE = 1;
    T1CONbits.TON = 1;
}
```

#### Bucle principal y rutina de interrupción (`_T1Interrupt`)

El programa principal queda en espera pasiva (`while(1);`), delegando la conmutación del pin a la rutina de servicio de interrupción `_T1Interrupt`, que invierte `RB8` y borra obligatoriamente el flag `IFS0bits.T1IF` antes de retornar.

```c
int main(void) 
{
    init_clock_signal();
    init_ports();
    init_t1();
    
    while(1);

    return 0;
}

void __attribute__((interrupt(no_auto_psv))) _T1Interrupt(void)
{
    PORTBbits.RB8 = !LATBbits.LATB8;
    IFS0bits.T1IF = 0;
}
```

#### Resultados

Al conmutar `RB8` cada $100\text{ ms}$, el periodo completo de la onda cuadrada resultante es de $200\text{ ms}$ ($5\text{ Hz}$), tal como se comprueba en el osciloscopio.

<figure align="center">
  <img src="resources/Practica2/2-1a.png" width="500">
  <figcaption><i>Figura 4: Onda cuadrada en RB8 generada por el Timer 1 en el osciloscopio.</i></figcaption>
</figure>
<figure align="center">
  <img src="resources/Practica2/2-1b.png" width="500">
  <figcaption><i>Figura 5: Consumo eléctrico registrado en la fuente durante la práctica 2, apartado 1.</i></figcaption>
</figure>

### Apartado 2: Timers 4 y 5 combinados (32 bits) cada $5\text{ s}$

#### Cálculo de `PR5:PR4`

Para $T = 5\text{ s}$ con el mismo preescalado $1:256$ ($f_{\text{tick}} = 234\,000\text{ Hz}$):

$$N_{\text{cuentas}} = 234\,000 \times 5 = 1\,170\,000\text{ cuentas}$$

Este valor supera la capacidad de un registro de 16 bits ($65\,535$), por lo que se unen Timer 4 (parte baja) y Timer 5 (parte alta) activando `T4CONbits.T32 = 1`. En hexadecimal, $1\,170\,000 = \text{0x0011DA50}$ (o $\text{0x0011DA4F}$ restando $1$). En la implementación probada en el laboratorio se cargó `PR5 = 0x0011` y `PR4 = 0xDC00` ($\text{0x0011DC00} = 1\,170\,432$ cuentas $\approx 5{,}00185\text{ s}$, una desviación de $+1{,}85\text{ ms}$ imperceptible en $5\text{ s}$).

#### Modificaciones respecto al Apartado 1

Se mantienen intactos la configuración base, `init_clock_signal()` e `init_ports()`. En `main()` únicamente cambia la llamada `init_t1();` por `init_t45();`, y se sustituyen la función de configuración del temporizador y la ISR:

- **Configuración de 32 bits (`init_t45`)**: todos los bits de control residen en `T4CON` (donde `T32 = 1` acopla Timer 4 y Timer 5), el periodo se divide entre `PR5` (16 bits altos) y `PR4` (16 bits bajos), y las interrupciones se gestionan a través del temporizador impar (**Timer 5**: `IPC7bits.T5IP`, `IFS1bits.T5IF`, `IEC1bits.T5IE`).
- **Rutina `_T5Interrupt`**: conmuta directamente `LATBbits.LATB8` y borra `IFS1bits.T5IF = 0`.

```c
void init_t45()
{
    T4CONbits.TSIDL = 1;
    T4CONbits.TGATE = 0;
    T4CONbits.TCS = 0;
    T4CONbits.TCKPS = 0b11;
    T4CONbits.T32 = 1;
    
    PR4 = 0xDC00;
    PR5 = 0x0011;
    
    IPC7bits.T5IP = 7;
    IFS1bits.T5IF = 0;
    IEC1bits.T5IE = 1;
    T4CONbits.TON = 1;
}
```

```c
void __attribute__((interrupt(no_auto_psv))) _T5Interrupt(void)
{
    LATBbits.LATB8 = !LATBbits.LATB8;
    IFS1bits.T5IF = 0;
}
```

#### Resultados

En el osciloscopio en modo *Scan* se comprueba la conmutación periódica de `RB8` cada $5\text{ s}$ (periodo completo de $10\text{ s}$).

<figure align="center">
  <img src="resources/Practica2/2-2a.png" width="500">
  <figcaption><i>Figura 6: Señal en RB8 generada por los Timers 4 y 5 combinados en el osciloscopio.</i></figcaption>
</figure>
<figure align="center">
  <img src="resources/Practica2/2-2b.png" width="500">
  <figcaption><i>Figura 7: Consumo eléctrico registrado en la fuente durante la práctica 2, apartado 2.</i></figcaption>
</figure>

---

## Práctica 3: USART

### Apartado 1: Configuración base de la USART1

#### Bits de configuración e inclusiones

A partir de esta práctica se actualiza la plantilla de `#pragma config` activando `PLLKEN = ON` (espera al enganche del PLL), `IOL1WAY = ON` (bloquea el remapeo de pines tras la configuración inicial) e `IESO = ON` (arranque en dos velocidades FRC $\rightarrow$ PRI), y se incluye `<libpic30.h>` para disponer de `__delay32()`.

```c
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

#include "xc.h"
#include <libpic30.h> // Para __delay32
```

#### Sistema de reloj (`init_clock_signal`)

La configuración del PLL ($F_{OSC} = 119{,}808\text{ MHz}$, $F_{CY} = 59{,}904\text{ MHz}$) se implementa en la función `init_clock_signal()`, reutilizada de forma idéntica en las prácticas 3, 4 y 5:

```c
void init_clock_signal(void)
{
    RCONbits.SWDTEN = 0; // Desactiva el watchdog

    PLLFBDbits.PLLDIV = 63; // M = PLLDIV + 2 = 65  ->  PLLDIV = 63
    CLKDIVbits.PLLPOST = 0; // N2 = 2
    CLKDIVbits.PLLPRE = 0;  // N1 = 2

    // Cambio de reloj para usar la PLL
    __builtin_write_OSCCONH(0x03); // Pide el oscilador primario con PLL
    __builtin_write_OSCCONL(0x01); // Empieza el cambio

    while (OSCCONbits.COSC != 0b011); // Espera a que el cambio se haga
    while (OSCCONbits.LOCK != 1) {};  // Espera a que la PLL esté enganchada
}
```

#### Cálculo del generador de baudios (`U1BRG`) y espera inicial

Con $F_{CY} = 59{,}904\text{ MHz}$, el modo estándar de 16 ciclos por bit (`BRGH = 0`) y una velocidad objetivo de $9600\text{ baudios}$:

$$\text{U1BRG} = \frac{F_{CY}}{16 \times \text{BaudRate}} - 1 = \frac{59\,904\,000}{16 \times 9600} - 1 = 390 - 1 = 389$$

Al resultar un cociente exacto, el error de tasa de baudios es del $0\,\%$. Además, tras activar la transmisión (`UTXEN = 1`) debe aguardarse al menos un tiempo de bit ($T_{\text{bit}} = 1 / 9600 \approx 104{,}17\ \mu\text{s}$) para estabilizar la línea en reposo (`__delay32(5710)`).

#### Remapeo de pines (PPS) y configuración de la USART1 (`init_uart1`)

- **PPS (*Peripheral Pin Select*)**: `RPINR18bits.U1RXR = 0b0101100` (`44`) conecta la entrada `U1RX` al pin `RPI44` (`TRISB12 = 1`), mientras que `RPOR4bits.RP43R = 0b000001` asigna el código de salida `1` (`U1TX`) al pin `RP43` (`TRISB11 = 0`).
- **Trama y habilitación**: `PDSEL = 0b00` (8 bits sin paridad), `STSEL = 0` (1 bit de parada), `BRGH = 0`, `URXISEL = 0b00` (aviso por cada carácter recibido), y encendido en orden estricto (`UARTEN = 1` antes que `UTXEN = 1`).

```c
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
```

#### Función `main` del Apartado 1

El primer programa únicamente inicializa el reloj y la USART1 para dejar el periférico configurado:

```c
int main(void) {
    init_clock_signal();
    init_uart1();

    while (1) {}
    return 0;
}
```

### Apartado 2: Envío continuo de `'0'` a `'9'`

Mantiene intactos `#pragma config`, `init_clock_signal()` e `init_uart1()` del Apartado 1. Añade únicamente la función auxiliar de envío `uart1_putc()` y actualiza `main()` para transmitir de forma cíclica:

- **`uart1_putc(char c)`**: consulta el flag de buffer lleno `U1STAbits.UTXBF` antes de escribir el carácter en `U1TXREG`, evitando sobrescribir el FIFO hardware de transmisión.
- **`main()`**: recorre `'0'` a `'9'` en bucle cerrado sin pausas entre envíos.

```c
void uart1_putc(char c)
{
    while (U1STAbits.UTXBF);        // Espera si el buffer de transmisión está lleno
    U1TXREG = c;                    // Envía el carácter
}

int main(void) {
    char c = '0';

    init_clock_signal();
    init_uart1();

    while (1) {
        uart1_putc(c);
        c++;
        if (c > '9') {              // Después del '9' vuelve al '0'
            c = '0';
        }
    }
    return 0;
}
```

#### Resultados

El terminal `minicom` configurado a `9600 8N1` recibe de manera continua y sin errores la secuencia `0123456789`.

<figure align="center">
  <img src="resources/Practica3/2-1.png" width="600">
  <figcaption><i>Figura 8: Recepción continua de la secuencia de dígitos en minicom.</i></figcaption>
</figure>

### Apartado 3: Envío de `'0'` a `'9'` cada $1\text{ s}$

#### Cálculo del periodo de $1\text{ s}$

Con $F_{CY} = 59{,}904\text{ MHz}$ y el Timer 4/5 en modo 32 bits (`T32 = 1`) con preescalado `1:256`:

$$N_{\text{cuentas}} = \frac{59\,904\,000}{256} \times 1\text{ s} = 234\,000\text{ cuentas} \implies \text{PR} = 234\,000 - 1 = 233\,999 = \text{0x0003920F}$$

Por tanto, se carga `PR5 = 0x0003` y `PR4 = 0x920F`.

#### Modificaciones respecto al Apartado 2

Conserva idénticos los pragmas, `init_clock_signal()`, `init_uart1()` y `uart1_putc()`. Se añade el temporizador de 32 bits `init_t45()` y la ISR `_T5Interrupt()`, moviendo la lógica de envío a la interrupción:

```c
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

int main(void) {
    init_clock_signal();
    init_uart1();
    init_t45();

    while (1) {}                     // Todo el trabajo lo hace la interrupción
    return 0;
}
```

#### Resultados

Se observa en `minicom` cómo los dígitos aparecen a razón de un carácter cada segundo siguiendo la secuencia `0123456789`.

<figure align="center">
  <img src="resources/Practica3/3-1.png" width="600">
  <figcaption><i>Figura 9: Envío temporizado de dígitos en minicom.</i></figcaption>
</figure>

### Apartado 4: Eco por interrupción de recepción

#### Modificaciones respecto al Apartado 1

Partiendo de la base del Apartado 1 (sin `uart1_putc` ni Timer 4/5), se habilita la interrupción de recepción de la USART1 (`init_uart1_rx_interrupt()`) y se implementa `_U1RXInterrupt()`:

- **`init_uart1_rx_interrupt()`**: fija prioridad `U1RXIP = 4`, borra el flag `U1RXIF = 0` y activa la interrupción `U1RXIE = 1`.
- **`_U1RXInterrupt()`**: borra el aviso `U1RXIF`, vacía la FIFO de recepción mientras `U1STAbits.URXDA` valga `1` leyendo `U1RXREG` y devolviendo cada byte por `U1TXREG` (tras esperar `!U1STAbits.UTXBF`), y limpia el bit de desbordamiento `U1STAbits.OERR` si se hubiera producido para no bloquear futuras recepciones.

```c
void init_uart1_rx_interrupt(void)
{
    IPC2bits.U1RXIP = 4;             // Prioridad (de 1 a 7; 0 la desactiva)
    IFS0bits.U1RXIF = 0;             // Borra el aviso antes de activar la interrupción
    IEC0bits.U1RXIE = 1;             // Activa la interrupción de recepción de la UART1
}

void __attribute__((interrupt(no_auto_psv))) _U1RXInterrupt(void)
{
    IFS0bits.U1RXIF = 0;             // Borra el aviso

    while (U1STAbits.URXDA) {        // Mientras haya caracteres recibidos
        char dato = U1RXREG;         // Lee el carácter (al leerlo sale del buffer)
        while (U1STAbits.UTXBF);     // Espera hueco en el buffer de transmisión
        U1TXREG = dato;              // Lo devuelve: eco
    }

    if (U1STAbits.OERR) {            // Si el buffer se desborda, la UART deja de recibir
        U1STAbits.OERR = 0;          // hasta que se borra este error
    }
}

int main(void) {
    init_clock_signal();
    init_uart1();
    init_uart1_rx_interrupt();

    while (1) {}                     // Todo el trabajo lo hace la interrupción
    return 0;
}
```

#### Resultados

Con el eco local desactivado en `minicom`, el texto introducido por teclado aparece en pantalla al ser reenviado directamente por la ISR del dsPIC33.

<figure align="center">
  <img src="resources/Practica3/4-1.png" width="500">
  <figcaption><i>Figura 10: Prueba de eco interactivo en minicom.</i></figcaption>
</figure>

### Apartado 5: Envío periódico de mensajes mediante `printf`

#### Modificaciones respecto al Apartado 1

La librería estándar de XC16 redirige `printf` a través de la variable externa `__C30_UART`. Respecto al Apartado 1 únicamente se añaden:

1. **Cabecera y variable externa**:

```c
#include <stdio.h>    // Para printf

extern int __C30_UART;  // Indica qué UART usa printf
```

2. **Enlace de `stdout` al final de `init_uart1()`**:

```c
    __C30_UART = 1;                 // printf escribe por la UART1
```

3. **Bucle de envío en `main()`**: imprime un mensaje formateado con un contador creciente seguido de una espera bloqueante de $1\text{ s}$ ($59\,904\,000$ ciclos de instrucción mediante `__delay32`).

```c
int main(void) {
    unsigned int n = 0;

    init_clock_signal();
    init_uart1();

    while (1) {
        printf("Hola desde el dsPIC33 (mensaje %u)\r\n", n++);   // \r\n: nueva línea en minicom
        __delay32(59904000UL);       // 59904000 ciclos = 1 s
    }
    return 0;
}
```

#### Resultados

Las capturas de `minicom` muestran la recepción periódica cada segundo del mensaje formateado con `printf` junto con el incremento progresivo de su contador.

<figure align="center">
  <img src="resources/Practica3/5-1.png" width="500">
  <figcaption><i>Figura 11: Recepción periódica de mensajes con printf en minicom.</i></figcaption>
</figure>
<figure align="center">
  <img src="resources/Practica3/5-2.png" width="500">
  <figcaption><i>Figura 12: Continuidad de los mensajes periódicos recibidos en minicom.</i></figcaption>
</figure>

---

## Práctica 4: Convertidor Analógico-Digital (CAD)

### Configuración común reutilizada

Los bloques `#pragma config`, las inclusiones (`xc.h`, `libpic30.h`, `stdio.h`, `extern int __C30_UART;`), `init_clock_signal()` ($119{,}808\text{ MHz}$) e `init_uart1()` (9600 8N1 con `__C30_UART = 1`) en ambos apartados son idénticos a los de la **Práctica 3, Apartado 5**, por lo que no se duplican.

### Cálculos de configuración del CAD y temporizadores

1. **Resolución y referencias ($12\text{ bits}$):** con `VCFG = 0` ($AV_{SS} = 0\text{ V}$ a $AV_{DD} = 3{,}3\text{ V}$) y $2^{12} = 4096$ niveles, cada paso equivale a:

   $$\Delta V = \frac{3{,}3\text{ V}}{4096} \approx 0{,}806\text{ mV/nivel}$$

2. **Reloj de conversión ($T_{AD}$):** para el modo de $12\text{ bits}$, la hoja de características exige $T_{AD} \ge 117{,}6\text{ ns}$. Dado $T_{CY} = 1 / 59{,}904\text{ MHz} \approx 16{,}69\text{ ns}$ y la fórmula $T_{AD} = (\text{ADCS} + 1) \cdot T_{CY}$:
   - Con `ADCS = 6`: $T_{AD} = 7 \times 16{,}69\text{ ns} = 116{,}8\text{ ns} < 117{,}6\text{ ns}$ (no cumple).
   - Con `ADCS = 7`: $T_{AD} = 8 \times 16{,}69\text{ ns} = 133{,}5\text{ ns} \ge 117{,}6\text{ ns}$ (cumple).  
   La conversión completa de 12 bits dura $14\,T_{AD} \approx 1{,}87\ \mu\text{s}$.

3. **Tiempo de adquisición (`SAMP = 1`):**
   - En el Apartado 1 (entrada única `AN0`), el tiempo de carga del condensador al $99\,\%$ es $t = -RC\ln(0{,}01) \approx 269{,}9\text{ ns}$, equivalente a $269{,}9 / 16{,}69 \approx 16{,}1\text{ ciclos}$, redondeado a `__delay32(17)`.
   - En el Apartado 2 (alternancia entre `AN0` y el LDR en `AN1`, de mayor impedancia), se amplía el margen a $50\ \mu\text{s}$ (`__delay32(3000)`) para asegurar la carga completa del condensador al cambiar de pin.

4. **Temporizador 4/5 (32 bits, preescalado $1:256$):**
   - Para $1/3\text{ s}$ (Apartado 1): $\frac{59\,904\,000}{3 \times 256} = 78\,000 \implies \text{PR} = 77\,999 = \text{0x000130AF}$ (`PR5 = 0x0001`, `PR4 = 0x30AF`).
   - Para $1\text{ s}$ (Apartado 2): $\frac{59\,904\,000}{256} = 234\,000 \implies \text{PR} = 233\,999 = \text{0x0003920F}$ (`PR5 = 0x0003`, `PR4 = 0x920F`).

### Apartado 1 (fase inicial): Adquisición de `AN0` a 3 muestras/s

#### Configuración del CAD (`init_adc`) e interrupción (`_AD1Interrupt`)

La inicialización fija el pin `RA0` como entrada analógica (`TRISA0 = 1`, `ANSA0 = 1`, imprescindible para que el CAD no lea siempre `0`), selecciona funcionamiento a 12 bits en un único canal (`AD12B = 1`), formato entero sin signo (`FORM = 0`), disparo manual (`SSRCG = 0`, `SSRC = 0`, `ASAM = 0`), referencias `AVDD`/`AVSS` (`VCFG = 0`), sin escaneo automático (`CSCNA = 0`), una interrupción por muestra (`SMPI = 0`), almacenamiento siempre en `ADC1BUF0` (`BUFM = 0`, `ADDMAEN = 0`), multiplexor `MUXA` (`ALTS = 0`), reloj derivado del sistema (`ADRC = 0`, `ADCS = 7`) y canal 0 apuntando a `AN0` frente a `VREFL` (`CH0SA = 0`, `CH0NA = 0`).

La comunicación entre la ISR `_AD1Interrupt` y `main()` utiliza las variables `volatile` `esperar_ADC` y `ADC_result`.

```c
void init_adc(void)
{
    // Pin AN0

    TRISAbits.TRISA0 = 1;   // RA0 como entrada
    // Es una entrada, no una salida digital.

    ANSELAbits.ANSA0 = 1;   // AN0 analógico
    // Si el pin fuera digital, el CAD leería siempre 0.


    AD1CON1bits.AD12B = 1;  // Funcionamiento a 12 bits con un solo canal
    // 12 bits dan 4096 niveles (cada nivel son 0.806 mV). El canal 0 es el único que hay en 12 bits.
    AD1CON1bits.ADSIDL = 1; // El módulo se para si la CPU entra en modo Idle
    AD1CON1bits.FORM = 0;   // Resultado como entero: 0000 dddd dddd dddd
    // El resultado es directamente un número entre 0 y 4095.

    // Poner SAMP a 0 termina el muestreo y empieza la conversión (modo manual)
    AD1CON1bits.SSRCG = 0;
    AD1CON1bits.SSRC = 0;
    // Así el programa decide cuándo empieza la conversión.

    AD1CON1bits.ASAM = 0;   // El muestreo empieza cuando se pone SAMP a 1
    // No es automático: lo empieza el programa.

    // Tensiones de referencia
    AD1CON2bits.VCFG = 0;   // Referencia alta = AVDD, referencia baja = AVSS
    // Así se miden tensiones entre 0 V y 3.3 V.

    AD1CON2bits.CSCNA = 0;  // No se recorren varias entradas
    // Solo se mide AN0.

    // Una interrupción por cada muestra convertida
    AD1CON2bits.SMPI = 0;
    // Cada muestra se envía antes de tomar la siguiente.

    // Modo de llenado del buffer: siempre desde el principio
    AD1CON2bits.BUFM = 0;
    // El resultado queda siempre en ADC1BUF0.

    AD1CON2bits.ALTS = 0;   // Siempre se usa la entrada de MUXA
    // No se alternan entradas.

    AD1CON3bits.ADRC = 0;   // El reloj del CAD sale del reloj del sistema
    // Es un reloj preciso y conocido.


    AD1CON3bits.ADCS = 7; // Divisor del reloj del CAD (TAD >= 117.6 ns)
    // El reloj del CAD (TAD) debe durar al menos 117.6 ns en 12 bits.
    // TAD = (ADCS + 1) * 16.69 ns, porque un ciclo de Fcy dura 16.69 ns.
    // Con ADCS = 7: TAD = 8 * 16.69 = 133.5 ns, que cumple.
    // Con ADCS = 6: TAD = 116.8 ns, que no cumple.

    // Los resultados se guardan en ADC1BUF0..ADC1BUFF. No se usa DMA.
    AD1CON4bits.ADDMAEN = 0;

    AD1CHS0bits.CH0SA = 0; // Entrada positiva del canal 0: AN0
    AD1CHS0bits.CH0NA = 0; // Entrada negativa del canal 0: VREFL (masa)

    IPC3bits.AD1IP = 4;    // Prioridad de la interrupción (de 1 a 7; 0 la desactiva)
    IFS0bits.AD1IF = 0;    // Borra el aviso antes de activar la interrupción
    IEC0bits.AD1IE = 1;    // Activa la interrupción del CAD

    AD1CON1bits.ADON = 1;  // Enciende el CAD
    // El CAD requiere 20 us de estabilización; la primera muestra se toma 1/3 s después.
}

volatile char esperar_ADC = 1;       // 1 = el main espera la conversión; la ISR lo pone a 0
volatile int ADC_result = 0;         // Último valor leído (0 a 4095)

void __attribute__((interrupt(no_auto_psv))) _AD1Interrupt(void)
{
    esperar_ADC = 0;                 // Avisa al main: la conversión ha terminado
    ADC_result = ADC1BUF0;           // Guarda el resultado de la conversión
    IFS0bits.AD1IF = 0;              // Borra el aviso (si no se borra, la interrupción se repite)
}
```

#### Temporizador de $1/3\text{ s}$ y bucle de adquisición (`init_t45`, `_T5Interrupt` y `main`)

El Timer 4/5 genera la cadencia de muestreo bajando el flag `esperar_timer` cada $1/3\text{ s}$. En `main()`, cada ciclo espera al temporizador, inicia el muestreo (`SAMP = 1`), aguarda $17\text{ ciclos}$, lanza la conversión (`SAMP = 0`), espera a la ISR del CAD (`esperar_ADC`) y envía el valor entero por `printf`.

```c
volatile char esperar_timer = 1;     // 1 = el main espera al timer; la ISR lo pone a 0 cada 1/3 s

void init_t45(void)
{
    // 3 muestras por segundo = una cada 1/3 s = 59904000 / 3 = 19968000 ciclos.
    // Un timer de 16 bits no llega, así que se unen Timer4 y Timer5 en uno de 32 bits.
    // Con prescaler 1:256: 19968000 / 256 = 78000 cuentas, y PR = 78000 - 1 = 77999 = 0x000130AF.
    T4CONbits.TON = 0;               // Parado mientras se configura
    T4CONbits.TGATE = 0;
    T4CONbits.TCS = 0;               // Reloj interno (Fcy)
    T4CONbits.TCKPS = 0b11;          // Prescaler 1:256
    T4CONbits.T32 = 1;               // Timer4 y Timer5 forman un timer de 32 bits

    PR5 = 0x0001;                    // Parte alta del periodo
    PR4 = 0x30AF;                    // Parte baja del periodo

    // En 32 bits se usa la interrupción de Timer5
    IPC7bits.T5IP = 4;
    IFS1bits.T5IF = 0;
    IEC1bits.T5IE = 1;
    T4CONbits.TON = 1;               // Arranca el timer
}

void __attribute__((interrupt(no_auto_psv))) _T5Interrupt(void)
{
    esperar_timer = 0;               // Avisa al main: toca tomar una muestra
    IFS1bits.T5IF = 0;               // Borra el aviso
}

int main(void) {
    init_clock_signal();
    init_uart1();
    init_adc();
    init_t45();

    while (1) {
        // Esperar aviso del timer (cada 1/3 s)
        while (esperar_timer);
        esperar_timer = 1;           // Se vuelve a poner a 1 para esperar el siguiente aviso

        // Comenzar muestreo (adquisición)
        AD1CON1bits.SAMP = 1;

        // Esperar adquisición: tiempo de carga del condensador al 99 %:
        // t = -RC*ln(0.01) = 2.699e-7 s; Tcy = 1/59.904 MHz = 1.669e-8 s
        // t / Tcy = 16.1 ciclos -> se redondea hacia arriba: 17
        __delay32(17);

        // Comenzar conversión
        AD1CON1bits.SAMP = 0;

        // Esperar interrupción del CAD (la conversión dura 14 TAD = 1.9 us)
        while (esperar_ADC);
        esperar_ADC = 1;             // Se vuelve a poner a 1 para la siguiente conversión

        // Enviar la muestra por la USART
        printf("%d\r\n", ADC_result);
    }
    return 0;
}
```

#### Resultados

Variando el potenciómetro conectado a `AN0` se comprueba en el terminal el recorrido de las lecturas digitales de $12\text{ bits}$ desde el valor mínimo hasta valores intermedios y altos estables, reflejando fielmente los cambios de tensión aplicados en la entrada.

<figure align="center">
  <img src="resources/Practica4/1-1.jpeg" width="500">
  <figcaption><i>Figura 13: Lecturas de AN0 en el terminal con la entrada en su valor mínimo.</i></figcaption>
</figure>
<figure align="center">
  <img src="resources/Practica4/1-2.jpeg" width="500">
  <figcaption><i>Figura 14: Transición de las lecturas de AN0 hacia un valor intermedio estable.</i></figcaption>
</figure>
<figure align="center">
  <img src="resources/Practica4/1-3.jpeg" width="500">
  <figcaption><i>Figura 15: Lecturas estables de AN0 con una tensión de entrada elevada.</i></figcaption>
</figure>
<figure align="center">
  <img src="resources/Practica4/1-4.jpeg" width="500">
  <figcaption><i>Figura 16: Respuesta de las lecturas de AN0 ante un ajuste de la tensión de entrada.</i></figcaption>
</figure>
<figure align="center">
  <img src="resources/Practica4/1-5.jpeg" width="500">
  <figcaption><i>Figura 17: Estabilización de las lecturas de AN0 en el terminal.</i></figcaption>
</figure>

### Apartado 2 (versión completa): Adquisición de `AN0` (tensión) y `AN1` (LDR) cada $1\text{ s}$

#### Modificaciones respecto al Apartado 1

Se mantienen sin cambios la base de reloj/USART, `_AD1Interrupt()`, `_T5Interrupt()` y todos los registros de configuración del CAD en `init_adc()` salvo la incorporación del segundo pin analógico. Los cambios concretos son cuatro:

1. **Habilitación del pin `AN1` en `init_adc()`**: se añade `RA1` como entrada analógica (`TRISA1 = 1`, `ANSA1 = 1`), manteniendo `CSCNA = 0` porque las dos entradas se seleccionan secuencialmente por software con `CH0SA`.

```c
    // Pines AN0 (tensión) y AN1 (LDR)

    TRISAbits.TRISA0 = 1;   // RA0 (AN0) como entrada
    TRISAbits.TRISA1 = 1;   // RA1 (AN1) como entrada
    // Son entradas, no salidas digitales.

    ANSELAbits.ANSA0 = 1;   // AN0 analógico
    ANSELAbits.ANSA1 = 1;   // AN1 analógico
    // Si los pines fueran digitales, el CAD leería siempre 0.
```

2. **Periodo de $1\text{ s}$ en `init_t45()`**: se reemplazan `PR5` y `PR4` con el valor de $1\text{ s}$ calculado anteriormente:

```c
    PR5 = 0x0003;                    // Parte alta del periodo
    PR4 = 0x920F;                    // Parte baja del periodo
```

3. **Función reutilizable `leer_entrada(unsigned char entrada)`**: encapsula la selección de entrada en el canal 0 (`AD1CHS0bits.CH0SA = entrada`), el muestreo manual con espera ampliada a $50\ \mu\text{s}$ (`__delay32(3000)` para compensar la mayor impedancia del LDR), el disparo de conversión (`SAMP = 0`) y la espera a la interrupción del CAD.

```c
// Mide una entrada analógica y devuelve el valor digitalizado (0 a 4095)
int leer_entrada(unsigned char entrada)
{
    AD1CHS0bits.CH0SA = entrada;     // Elige la entrada del canal 0 (0 = AN0, 1 = AN1)

    // Comenzar muestreo (adquisición)
    AD1CON1bits.SAMP = 1;

    // Esperar adquisición: 3000 ciclos = 50 us.
    // Al alternar entre AN0 y AN1 el condensador de muestreo debe cargarse a la nueva tensión
    // y el LDR puede presentar una impedancia elevada, por lo que se adopta un margen amplio.
    __delay32(3000);

    // Comenzar conversión
    AD1CON1bits.SAMP = 0;

    // Esperar interrupción del CAD (la conversión dura 14 TAD = 1.9 us)
    while (esperar_ADC);
    esperar_ADC = 1;                 // Se vuelve a poner a 1 para la siguiente conversión

    return ADC_result;
}
```

4. **Nuevo bucle `main()`**: cada segundo lee `AN0` e imprime su valor antes de leer y enviar `AN1 (LDR)`, cumpliendo el requisito del enunciado de enviar cada muestra antes de adquirir la siguiente. Para convertir a milivoltios se usa aritmética `unsigned long` (`3300UL`, `4096UL`) evitando el desbordamiento de `int` de 16 bits.

```c
int main(void) {
    int valor;

    init_clock_signal();
    init_uart1();
    init_adc();
    init_t45();

    while (1) {
        // Esperar aviso del timer (cada segundo)
        while (esperar_timer);
        esperar_timer = 1;           // Se vuelve a poner a 1 para esperar el siguiente aviso

        // Milivoltios = valor * 3300 / 4096. Se usa 3300UL porque un int de 16 bits
        // se desbordaría en la multiplicación.
        valor = leer_entrada(0);     // AN0: tensión
        printf("AN0 = %4d  (%4u mV)\r\n", valor, (unsigned int)((valor * 3300UL) / 4096UL));

        valor = leer_entrada(1);     // AN1: LDR (sensor de luz)
        printf("AN1 (LDR) = %4d  (%4u mV)\r\n", valor, (unsigned int)((valor * 3300UL) / 4096UL));
    }
    return 0;
}
```

#### Resultados

Se realizaron dos series de pruebas en laboratorio verificando la independencia entre ambos canales:

- **Respuesta del LDR (`AN1`) frente a cambios de iluminación:** manteniendo estable la lectura de `AN0`, al variar la luz incidente sobre el sensor se observa una variación clara y rápida en las lecturas y milivoltios de `AN1 (LDR)`.

<figure align="center">
  <img src="resources/Practica4/2-1.jpeg" width="420">
  <figcaption><i>Figura 18: Montaje de prueba iluminando directamente el sensor LDR de la placa.</i></figcaption>
</figure>
<figure align="center">
  <img src="resources/Practica4/2-2.jpeg" width="420">
  <figcaption><i>Figura 19: Respuesta de AN1 (LDR) en el terminal ante variaciones de iluminación con AN0 estable.</i></figcaption>
</figure>
<figure align="center">
  <img src="resources/Practica4/2-3.jpeg" width="420">
  <figcaption><i>Figura 20: Variación de las lecturas del LDR al cambiar la iluminación ambiente manteniendo AN0 constante.</i></figcaption>
</figure>

- **Respuesta del potenciómetro `RV1` (`AN0`):** al girar el potenciómetro desde valores intermedios hasta el mínimo y posteriormente hacia el máximo, las lecturas de `AN0` recorren el rango de tensión mientras `AN1 (LDR)` permanece estable, confirmando la independencia entre ambos canales gracias al tiempo de adquisición de $50\ \mu\text{s}$.

<figure align="center">
  <img src="resources/Practica4/2-4.jpeg" width="420">
  <figcaption><i>Figura 21: Ajuste manual del potenciómetro RV1 conectado a la entrada analógica AN0.</i></figcaption>
</figure>
<figure align="center">
  <img src="resources/Practica4/2-5.jpeg" width="420">
  <figcaption><i>Figura 22: Descenso de las lecturas de AN0 al girar el potenciómetro hacia el mínimo manteniendo AN1 estable.</i></figcaption>
</figure>
<figure align="center">
  <img src="resources/Practica4/2-6.jpeg" width="420">
  <figcaption><i>Figura 23: Ascenso de las lecturas de AN0 al girar el potenciómetro hacia el máximo verificando la independencia entre canales.</i></figcaption>
</figure>

---

## Práctica 5: Watchdog Timer (WDT) y bajo consumo

### Cálculo de los periodos del WDT

El WDT se alimenta del oscilador interno de baja potencia LPRC ($f_{LPRC} \approx 32\text{ kHz}$), que permanece activo aunque el oscilador principal y el PLL se detengan durante el modo `Sleep()`. El periodo nominal viene dado por:

$$T_{WDT} \approx \frac{\text{WDTPRE} \times \text{WDTPOST}}{f_{LPRC}}$$

Fijando el preescalado `WDTPRE = PR32` ($1:32$), el reloj dividido resulta $32\text{ kHz} / 32 = 1\text{ kHz}$ ($1\text{ ms}$ por cuenta del postescalador):

- **Apartado 1 (`WDTPOST = PS128`):** $T_{WDT} \approx 1\text{ ms} \times 128 = 128\text{ ms}$ entre flancos (periodo completo de onda cuadrada $\approx 256\text{ ms}$).
- **Apartado 2 (`WDTPOST = PS1024`):** $T_{WDT} \approx 1\text{ ms} \times 1024 = 1024\text{ ms} \approx 1\text{ s}$ entre flancos (periodo completo $\approx 2{,}05\text{ s}$).

### Apartado 1: Temporización de ~128 ms en modo Sleep

#### Base reutilizada y bits de configuración `FWDT`

Los grupos `FICD`, `FPOR`, `FOSC`, `FOSCSEL` y `FGS`, así como `#include "xc.h"` y la función `init_clock_signal()` (que mantiene `RCONbits.SWDTEN = 0` durante el enganche del PLL), son idénticos a los de la Práctica 3. Únicamente se ajusta el bloque `FWDT` para fijar el escalado del WDT y dejar su control en manos del software:

```c
// FWDT
#pragma config WDTPOST = PS128          // Postescalado del WDT: 1:128 (1 ms * 128 = 128 ms)
#pragma config WDTPRE = PR32            // Preescalado del WDT: 1:32 (32 kHz / 32 = 1 kHz -> 1 ms)
#pragma config PLLKEN = ON              // El cambio de reloj espera a que la PLL esté enganchada
#pragma config WINDIS = OFF             // Watchdog en modo normal (sin ventana)
#pragma config FWDTEN = OFF             // Watchdog controlado por software (RCONbits.SWDTEN)
```

#### Configuración del puerto B (`init_ports`)

A diferencia de las prácticas 1 y 2, aquí se configura explícitamente `ANSELBbits.ANSB8 = 0` (por defecto tras reset los pines compartidos con entradas analógicas arrancan en modo analógico), se fija dirección de salida y se inicializa el latch a `0`:

```c
void init_ports(void)
{
    ANSELBbits.ANSB8 = 0; // RB8 como pin digital (por defecto tras reset es analógico)
    TRISBbits.TRISB8 = 0; // RB8 como salida
    LATBbits.LATB8 = 0;   // Estado inicial a nivel bajo
}
```

#### Activación del WDT y bucle de bajo consumo (`init_wdt` y `main`)

- **`init_wdt()`**: limpia los flags previos `WDTO` y `SLEEP` en `RCON` y habilita el WDT por software (`SWDTEN = 1`).
- **`main()`**: ejecuta la macro `Sleep()` (`PWRSAV #0`), que reinicia automáticamente el contador del WDT y detiene la CPU y el reloj principal. Cuando el WDT expira estando en modo *Sleep*, el microcontrolador **despierta** en la instrucción siguiente en lugar de reiniciarse; tras despertar, limpia los flags `RCONbits.SLEEP` y `RCONbits.WDTO` (tal como recomienda la hoja de datos) y conmuta `LATBbits.LATB8`.

```c
void init_wdt(void)
{
    RCONbits.WDTO = 0;   // Limpia el flag de time-out previo del WDT
    RCONbits.SLEEP = 0;  // Limpia el flag de salida de Sleep previo
    RCONbits.SWDTEN = 1; // Activa el WDT por software
}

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
```

#### Resultados

El osciloscopio en modo *Scan* confirma la conmutación periódica de `RB8` cada $\approx 128\text{ ms}$ en modo de bajo consumo.

<figure align="center">
  <img src="resources/Practica5/1-1.jpeg" width="600">
  <figcaption><i>Figura 24: Señal en RB8 en el osciloscopio y consumo en la fuente durante la práctica 5, apartado 1.</i></figcaption>
</figure>

### Apartado 2: Temporización de ~1 s (~1024 ms)

#### Modificación respecto al Apartado 1

Todo el código fuente (`init_clock_signal`, `init_ports`, `init_wdt`, `main` y el resto de `#pragma config`) permanece exactamente igual que en el Apartado 1. Únicamente se modifica el postescalador en `FWDT` de `PS128` a `PS1024`:

```c
#pragma config WDTPOST = PS1024         // Postescalado del WDT: 1:1024 (1 ms * 1024 = 1024 ms ~ 1 s)
```

#### Resultados

El osciloscopio en modo *Scan* muestra la señal cuadrada con conmutaciones de aproximadamente $1\text{ s}$ entre flancos ($1024\text{ ms}$ nominales).

<figure align="center">
  <img src="resources/Practica5/2-1.jpeg" width="600">
  <figcaption><i>Figura 25: Señal en RB8 en el osciloscopio y consumo en la fuente durante la práctica 5, apartado 2.</i></figcaption>
</figure>

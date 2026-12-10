# Ejercicios cortos sobre el microkernel (AuK)

En esta memoria se incluyen los cuatro ejercicios cortos realizados con el microkernel AuK sobre el dsPIC33EP512GM604. De cada ejercicio se indica el enunciado, la solución planteada y los resultados obtenidos.

## Índice

1. [Configuración común para los cuatro ejercicios](#configuración-común-para-los-cuatro-ejercicios)
2. [Ejercicio 1](#ejercicio-1)
3. [Ejercicio 2](#ejercicio-2)
4. [Ejercicio 3](#ejercicio-3)
5. [Ejercicio 4](#ejercicio-4)

<div style="page-break-after: always;"></div>

## Configuración común para los cuatro ejercicios

### Bits de configuración (`#pragma config`)

Los bits de configuración fijan cómo arranca el chip: el oscilador, el watchdog y el depurador (Table 30-2).

| Código | Justificación |
| --- | --- |
| **`// FICD`** | |
| `#pragma config ICS = PGD1` | Se selecciona el par de pines PGEC1/PGED1 como canal de comunicación con el depurador (ICS = 11) |
| `#pragma config JTAGEN = OFF` | Se desactiva el JTAG porque comparte pin con RB8 (TCK). Si siguiera activo, el módulo JTAG se quedaría con el pin y no se podría usar como salida digital |
| **`// FWDT`** | |
| `#pragma config PLLKEN = ON` | Al pasar a la PLL, el micro espera a que esté enganchada antes de usar su señal como reloj, de modo que nunca trabaja con una frecuencia inestable |
| `#pragma config FWDTEN = OFF` | El watchdog queda bajo control del software y se apaga con `RCONbits.SWDTEN = 0`. Si estuviera siempre activo, reiniciaría el chip cada cierto tiempo, porque los programas nunca lo limpian |
| **`// FOSC`** | |
| `#pragma config POSCMD = XT` | Se usa el modo XT porque cubre cristales de $3{,}5$ a $10\text{ MHz}$ (parameter OS10, Table 33-16) y el de la placa es de $7{,}3728\text{ MHz}$ |
| `#pragma config FCKSM = CSECMD` | Se permite cambiar de oscilador con el micro en marcha, algo necesario para pasar del cristal a la PLL; el monitor de fallo de reloj queda desactivado |
| **`// FOSCSEL`** | |
| `#pragma config FNOSC = PRI` | El micro arranca directamente con el cristal, sin PLL (Table 9-1); la PLL se activa más tarde por software |

### Reloj (`init_clock_signal`)

Se utiliza la misma configuración del reloj que en las otras prácticas: el cristal de $7{,}3728\text{ MHz}$ y la PLL para subir la frecuencia (Equation 9-2):

$$F_{OSC} = F_{IN} \times \frac{M}{N_1 \times N_2}$$

Se eligen los divisores mínimos, `PLLPRE` = 0 y `PLLPOST` = 0, con lo que $N_1 = \text{PLLPRE} + 2 = 2$ y $N_2 = 2 \times (\text{PLLPOST} + 1) = 2$. Con ellos se despeja $M$ para $F_{OSC} = 119{,}808\text{ MHz}$:

$$M = \frac{F_{OSC} \times N_1 \times N_2}{F_{IN}} = \frac{119{,}808 \times 2 \times 2}{7{,}3728} = 65 \implies \text{PLLDIV} = M - 2 = 63$$

| Código | Justificación |
| --- | --- |
| `RCONbits.SWDTEN = 0;` | Apaga el watchdog por software; esto es posible porque `FWDTEN = OFF` lo deja bajo control del software |
| `PLLFBDbits.PLLDIV = 63;` | Con `PLLDIV` = 63 el multiplicador resulta $M = 63 + 2 = 65$ |
| `CLKDIVbits.PLLPOST = 0;` | El divisor de salida resulta $N_2 = 2 \times (0 + 1) = 2$ |
| `CLKDIVbits.PLLPRE = 0;` | El divisor de entrada resulta $N_1 = 0 + 2 = 2$ |
| `__builtin_write_OSCCONH(0x03);` | Selecciona el oscilador primario con PLL (NOSC = 011, Table 9-1). Se usa la función builtin porque OSCCON está protegido y exige una secuencia de desbloqueo (Register 9-1) |
| `__builtin_write_OSCCONL(0x01);` | Con OSWEN = 1 se solicita el cambio de oscilador |
| `while (OSCCONbits.COSC != 0b011);` | Se espera a que COSC valga 011, señal de que el cambio de oscilador ya se ha completado |
| `while (OSCCONbits.LOCK != 1) {};` | Se espera a que LOCK valga 1, es decir, a que la PLL esté enganchada |

Con esto $F_{OSC} = 119{,}808\text{ MHz}$ (el máximo es $140\text{ MHz}$ a $85\,^\circ\text{C}$, Section 9.1) y $F_{CY} = F_{OSC}/2 = 59{,}904\text{ MHz}$ (Equation 9-1), por debajo de $70\text{ MIPS}$. Los límites de la PLL también se cumplen:

| Magnitud | Valor | Rango del datasheet |
| --- | --- | --- |
| $F_{IN} / N_1$ | $3{,}6864\text{ MHz}$ | de $0{,}8$ a $8\text{ MHz}$ (parameter OS50, Table 33-17) |
| $F_{SYS} = F_{IN} \times M / N_1$ | $239{,}616\text{ MHz}$ | de $120$ a $340\text{ MHz}$ (Equation 9-3, parameter OS51, Table 33-17) |

### Planificador (`init_AuK`)

| Código | Justificación |
| --- | --- |
| `init_AuK(59.904E6, 0.02);` | Recibe $F_{CY}$ en Hz y el tic de $20\text{ ms}$. Con ellos AuK programa el Timer 1 para que el planificador se ejecute en cada tic: con preescalado $1:64$, $\text{PR1} = \frac{59{,}904 \times 10^6 \times 0{,}02}{64} = 18720$, que cabe en 16 bits |
| `create_task(__builtin_tblpage(f), __builtin_tbloffset(f), pila, prioridad);` | Crea un proceso. La pila se indica en palabras y cuanto mayor es el número de prioridad, más prioridad tiene (el proceso idle usa la 0) |
| `start_AuK();` | Arranca el planificador; la función no vuelve |

Todos los tiempos se expresan en tics: $200\text{ ms}$ son 10 tics y $1\text{ s}$ son 50 tics. Las interrupciones del kernel (Timer 1 e INT2) usan la prioridad 7, así que las interrupciones de usuario deben ser de prioridad 6 o menor.

**Memoria para las pilas.** AuK reserva un único bloque de 3000 palabras de 16 bits y de ahí toma la pila de cada proceso al llamar a `create_task`, incluida la del idle (100 palabras). Si no queda sitio, el proceso no se crea, así que la suma de todas las pilas no puede superar 3000. Cada pila debe cubrir al menos el contexto guardado en un cambio de proceso (34 palabras) más las variables locales y llamadas del proceso; por eso se usan 200 palabras cuando solo hay variables locales y 300 cuando se llama a `printf`.

### Pines (`init_ports`)

| Código | Justificación |
| --- | --- |
| `ANSELBbits.ANSB7 = 0;` | RB7 debe ser digital. Tras el reset ANSELB vale 0x010F (Table 4-51), así que ya lo es de partida y la línea solo lo deja explícito |
| `ANSELBbits.ANSB8 = 0;` | RB8 es analógico tras el reset (ANSB8 = 1), así que hay que pasarlo a digital |
| `TRISBbits.TRISB7 = 0;` | RB7 se configura como salida (pin 43 del chip) |
| `TRISBbits.TRISB8 = 0;` | RB8 se configura como salida (pin 44 del chip) |
| `LATBbits.LATB8 ^= 1;` | Invierte el pin con una sola instrucción (BTG) sobre el registro LAT, por lo que el cambio es rápido |

### USART1 (ejercicios 2, 3 y 4)

La USART1 se configura a $9600\text{ baudios}$, 8N1, como en la Práctica 3. Con $F_{CY} = 59{,}904\text{ MHz}$ y `BRGH = 0`:

$$\text{U1BRG} = \frac{F_{CY}}{16 \times \text{BaudRate}} - 1 = \frac{59\,904\,000}{16 \times 9600} - 1 = 390 - 1 = 389$$

El cociente es exacto, así que el error de velocidad es del $0\,\%$.

| Código | Justificación |
| --- | --- |
| `RPINR18bits.U1RXR = 0b0101100;` | La entrada de la UART (U1RX) se conecta al pin RPI44, que es RB12 (Register 11-14) |
| `TRISBbits.TRISB12 = 1;` | RB12 pasa a entrada, porque por ahí llegan los datos |
| `RPOR4bits.RP43R = 0b000001;` | La salida de la UART (U1TX) se asigna a RP43, que es RB11 (código 000001, Table 11-3) |
| `TRISBbits.TRISB11 = 0;` | RB11 pasa a salida, porque por ahí se envían los datos |
| `U1MODEbits.PDSEL = 0b00;` | 8 bits de datos y sin paridad (Register 20-1) |
| `U1MODEbits.STSEL = 0;` | Un bit de stop |
| `U1MODEbits.BRGH = 0;` | Modo de velocidad normal: cada bit dura 16 ciclos del generador de baudios |
| `U1STAbits.URXISEL = 0b00;` | Se genera una interrupción cada vez que llega un carácter (Register 20-2) |
| `U1BRG = 389;` | Valor calculado más arriba |
| `U1MODEbits.UARTEN = 1;` | Enciende la UART |
| `U1STAbits.UTXEN = 1;` | Enciende el transmisor, algo que debe hacerse después de activar UARTEN |
| `__delay32(6240);` | Espera lo que dura un bit: $1 / 9600 = 104{,}17\ \mu\text{s}$, que equivalen a $6240$ ciclos de $F_{CY}$ |
| `__C30_UART = 1;` | Hace que `printf` escriba por la UART1 |

<div style="page-break-after: always;"></div>

## Ejercicio 1

### Enunciado

> Cree un sistema con dos procesos. El primero debe activarse cada $200\text{ ms}$ y cambiar 500 veces el estado del pin 8 del puerto B. Seguidamente debe bloquearse hasta su siguiente activación. El segundo debe trabajar con menor prioridad que el anterior, de forma indefinida, cambiando el estado del pin 7 del puerto B. Debe inicializarse el microkernel para activar el planificador cada $20\text{ ms}$.

### Solución planteada

Se crean dos procesos. P1 tiene prioridad 2 y P2 prioridad 1: cuando P1 despierta expulsa a P2, y P2 usa la CPU mientras P1 está bloqueado.

- **Periodo:** con un tic de $20\text{ ms}$, $200\text{ ms}$ son 10 tics. P1 suma 10 a su hora de despertar y llama a `delay_until`.
- **`hora_despertar` de tipo `unsigned long`:** `delay_until` despierta cuando `clock()` es igual al instante pedido y `clock()` es de 32 bits. Con un `int` de 16 bits el valor se desbordaría a los 10,9 minutos y P1 dejaría de despertar.
- **Pilas de 200 palabras:** solo hay variables locales. Con el idle suman 500 de las 3000 palabras.

```c
void P1(void)
{
    unsigned long hora_despertar = clock();  // Instante de activacion en tics
    int x;

    while (1) {
        for (x = 0; x < 500; x++) {
            LATBbits.LATB8 ^= 1;  // Invierte RB8
        }
        hora_despertar += 10;     // 200 ms / 20 ms = 10 tics
        delay_until(hora_despertar);  // Se bloquea hasta ese instante
    }
}

void P2(void)
{
    while (1) {
        LATBbits.LATB7 ^= 1;      // Invierte RB7
    }
}

int main(void) {
    init_clock_signal();
    init_ports();

    init_AuK(59.904E6, 0.02);     // Fcy en Hz y tic de 20 ms

    // Funcion, pila en palabras y prioridad (mayor numero = mas prioridad)
    create_task(__builtin_tblpage(P1), __builtin_tbloffset(P1), 200, 2);
    create_task(__builtin_tblpage(P2), __builtin_tbloffset(P2), 200, 1);

    start_AuK();                  // Arranca el planificador y no vuelve
    while (1) {}
    return 0;
}
```

### Resultados

RB8 (canal 2) genera una señal cada $200{,}0\text{ ms}$, el periodo pedido, y RB7 (canal 1) conmuta entre una señal y la siguiente (Figura 1).

<figure align="center">
  <img src="resources/Microkernel/20261204_201622.jpg" width="500">
  <figcaption><i>Figura 1: Señales de RB8 y RB7 con periodo de $200\text{ ms}$.</i></figcaption>
</figure>

Mientras RB8 genera la señal, conmuta con un periodo de $800\text{ ns}$ y RB7 se queda plana, porque P1 expulsa a P2 (Figura 2).

<figure align="center">
  <img src="resources/Microkernel/20261204_201745.jpg" width="500">
  <figcaption><i>Figura 2: Detalle de la señal de RB8.</i></figcaption>
</figure>

<div style="page-break-after: always;"></div>

## Ejercicio 2

### Enunciado

> El microkernel (AuK) debe inicializarse para que el planificador se active con un periodo de $20\text{ ms}$. Deben crearse entonces cinco procesos con el siguiente periodo de activación (50 + 50 * identificador_de_proceso). Esto implica que el proceso con id = 0 se activará con un periodo de 1s, el proceso con id = 1 lo hará con un periodo de 2s y así sucesivamente. Todos los procesos tendrán la misma prioridad. Cuando los procesos se activen, deberán escribir en pantalla su identificador (con salto de línea y retorno de carro), de forma excluyente.

### Solución planteada

Los cinco procesos ejecutan la misma función. Cada uno obtiene su identificador con `give_me_my_id()`, calcula su periodo y escribe con `printf` protegido por un mutex.

- **Prioridad 1 para todos:** lo exige el enunciado.
- **Mutex con techo 1:** con el protocolo de techo de prioridad (ICPP), el techo es la prioridad del proceso más prioritario que lo usa. Con igual prioridad no hay expulsión entre procesos, así que no sería estrictamente necesario, pero el enunciado pide escritura excluyente.
- **Pilas de 300 palabras:** `printf` necesita más pila. Con el idle suman 5 × 300 + 100 = 1600 de las 3000 palabras.
- **`hora_despertar += periodo`:** los instantes de escritura son múltiplos exactos del periodo, sin deriva por el tiempo de `printf`.

```c
Tmutex m_pantalla;                   // Mutex para printf

void proceso(void)
{
    int id = give_me_my_id();                      // Identificador de 0 a 4
    unsigned long periodo = 50 + 50 * (unsigned long)id;   // Periodo en tics, 50 tics = 1 s
    unsigned long hora_despertar = clock();  // Instante de activacion en tics

    while (1) {
        mutex_lock(&m_pantalla);                   // Un solo proceso a la vez en printf
        printf("%d\r\n", id);
        mutex_unlock(&m_pantalla);

        hora_despertar += periodo;
        delay_until(hora_despertar);  // Se bloquea hasta ese instante
    }
}

int main(void) {
    int i;

    init_clock_signal();
    init_uart1();

    init_AuK(59.904E6, 0.02);     // Fcy en Hz y tic de 20 ms
    mutex_init(&m_pantalla, 1);               // Techo igual a la prioridad de los usuarios

    // Los id salen de 0 a 4 en orden de creacion y printf necesita una pila de 300 palabras
    for (i = 0; i < 5; i++) {
        create_task(__builtin_tblpage(proceso), __builtin_tbloffset(proceso), 300, 1);
    }

    start_AuK();                  // Arranca el planificador y no vuelve
    while (1) {}
    return 0;
}
```

### Resultados

La captura muestra el patrón esperado: 0 1, 0 2, 0 1 3, 0, 0 1 2 4, 0, 0 1 3, 0 2. El proceso 0 sale cada segundo y los demás cada 2, 3, 4 y 5 segundos, con las líneas sin mezclarse (Figura 3).

<figure align="center">
  <img src="resources/Microkernel/apartado2.png" width="600">
  <figcaption><i>Figura 3: Salida en minicom.</i></figcaption>
</figure>

<div style="page-break-after: always;"></div>

## Ejercicio 3

### Enunciado

> Repita el ejercicio anterior, pero dando más prioridad al proceso con periodo de activación más corto. Teniendo en cuenta que printf no es una función re-entrante, ¿es necesario proteger su utilización frente a cambios de contexto?

### Solución planteada

El código es el del ejercicio 2 con dos cambios: la prioridad pasa a ser 5 − id (el proceso 0, de periodo $1\text{ s}$, tiene la 5 y el proceso 4, de periodo $5\text{ s}$, tiene la 1) y el techo del mutex pasa a 5, la mayor prioridad de sus usuarios.

```c
mutex_init(&m_pantalla, 5);   // Techo igual a la prioridad mas alta de los usuarios

for (i = 0; i < 5; i++) {
    create_task(__builtin_tblpage(proceso), __builtin_tbloffset(proceso), 300, 5 - i);
}
```

**Respuesta a la pregunta:** sí hay que proteger `printf`, porque no admite que otro proceso la use mientras una llamada está a medias. Con prioridades distintas, un proceso de más prioridad puede interrumpir a otro dentro de `printf`, y los textos saldrían mezclados. En el ejercicio 2 no pasaba porque todos tenían la misma prioridad.

El mutex con techo 5 lo evita: al tomarlo, un proceso sube a prioridad 5 y nadie más que use `printf` puede interrumpirlo hasta `mutex_unlock`.

### Resultados

La salida es igual que en el ejercicio 2 y empieza por 0 1 2 3 4. En cada grupo salen primero los procesos de más prioridad, es decir, los de menor identificador (Figura 4).

<figure align="center">
  <img src="resources/Microkernel/apartado3.png" width="600">
  <figcaption><i>Figura 4: Salida en minicom.</i></figcaption>
</figure>

<div style="page-break-after: always;"></div>

## Ejercicio 4

### Enunciado

> Cree un sistema que construya un driver para la recepción de mensajes de la USART1. Si el driver recibe el carácter 1 (código ASCII 49), deberá cambiar el estado del pin 8 del puerto B. Si recibe un 2 (código ASCII 50) deberá cambiar el estado del pin 7 del puerto B. Si se recibe cualquier otro carácter será ignorado.

### Solución planteada

Un proceso que comprobase continuamente la UART consumiría toda la CPU. En su lugar el proceso se bloquea en un semáforo y la interrupción de recepción lo despierta cuando llega un carácter.

| Código | Justificación |
| --- | --- |
| `init_semaphore(&sem_rx, 0);` | El semáforo empieza en 0, de modo que el proceso se bloquea al esperar |
| `IPC2bits.U1RXIP = 4;` | Prioridad 4 en los bits IPC2<14:12> (Table 7-1). Debe ser menor que la 7 del kernel, como exige AuK a las interrupciones de usuario |
| `IFS0bits.U1RXIF = 0;` | Borra el aviso de interrupción pendiente (IFS0<11>, Table 7-1) |
| `IEC0bits.U1RXIE = 0;` | La interrupción arranca desactivada y solo se activa cuando el proceso se pone a esperar (IEC0<11>, Table 7-1) |
| `if (U1STAbits.OERR) U1STAbits.OERR = 0;` | Si se pierde un carácter, la UART deja de recibir hasta que se borra el flag OERR (Register 20-2) |
| `while (!U1STAbits.URXDA) ...` | Si no hay ningún carácter, el proceso vuelve a dormirse, por lo que despertarse sin dato no causa ningún problema |
| `wait_within_driver(&sem_rx, (int *)&IEC0, 11);` | Activa U1RXIE (bit 11 de IEC0) y bloquea el proceso en el semáforo |
| `signal(&sem_rx);` | La interrupción despierta al proceso. Antes borra U1RXIF y desactiva U1RXIE para que no vuelva a saltar antes de leer `U1RXREG` |

El proceso `P_rx` tiene prioridad 1 y una pila de 200 palabras, que con el idle suman 300 de las 3000 disponibles.

```c
Tsemaphore sem_rx;                // La ISR avisa al proceso con este semaforo

void init_driver_uart1(void)
{
    init_semaphore(&sem_rx, 0);   // Contador a 0 para bloquear al proceso
    IPC2bits.U1RXIP = 4;          // Prioridad 4 en IPC2<14:12> menor que la 7 de AuK
    IFS0bits.U1RXIF = 0;          // Borra el aviso pendiente (IFS0<11>)
    IEC0bits.U1RXIE = 0;          // Apagada (IEC0<11>)
}

char driver_uart1_getc(void)
{
    if (U1STAbits.OERR) {         // Buffer desbordado
        U1STAbits.OERR = 0;       // Borrar OERR reinicia el buffer (Register 20-2)
    }

    while (!U1STAbits.URXDA) {    // URXDA = 0 no hay caracter
        // Activa U1RXIE (IEC0<11>) y bloquea al proceso
        wait_within_driver(&sem_rx, (int *)&IEC0, 11);
    }
    return U1RXREG;               // Lee el caracter recibido
}

void __attribute__((interrupt(no_auto_psv))) _U1RXInterrupt(void)
{
    IFS0bits.U1RXIF = 0;          // Borra el aviso (IFS0<11>)
    IEC0bits.U1RXIE = 0;          // Se apaga hasta la proxima espera
    signal(&sem_rx);              // Despierta al proceso
}

void P_rx(void)
{
    char c;

    while (1) {
        c = driver_uart1_getc();  // Espera un caracter

        if (c == '1') {           // ASCII 49
            LATBbits.LATB8 ^= 1;
        } else if (c == '2') {    // ASCII 50
            LATBbits.LATB7 ^= 1;
        }
        // Cualquier otro caracter se ignora
    }
}

int main(void) {
    init_clock_signal();
    init_ports();
    init_uart1();
    init_driver_uart1();

    init_AuK(59.904E6, 0.02);     // Fcy en Hz y tic de 20 ms
    create_task(__builtin_tblpage(P_rx), __builtin_tbloffset(P_rx), 200, 1);

    start_AuK();                  // Arranca el planificador y no vuelve
    while (1) {}
    return 0;
}
```

### Resultados

Al enviar un 1 por minicom cambia el nivel de RB8 y al enviar un 2 cambia el de RB7, cada uno por separado (Figura 5). El resto de caracteres se ignora.

<figure align="center">
  <img src="resources/Microkernel/apartado4.jpeg" width="500">
  <figcaption><i>Figura 5: Señales de RB8 y RB7 al enviar 1 y 2.</i></figcaption>
</figure>

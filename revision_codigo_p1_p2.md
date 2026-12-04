# Revisión de código y detalles técnicos (Prácticas 1 y 2)

Lista de comprobación con los fallos técnicos, inconsistencias y mejoras de limpieza detectados en los bloques de código de [memoria_practicas.md](memoria_practicas.md) (y en los archivos fuente correspondientes dentro de `Codigos/`), para revisarlos con calma antes de incorporarlos a la memoria definitiva.

---

## 1. Configuración de *Clock Switching* (`FCKSM`) incompatible en Práctica 1, Apartado 2

- [ ] **Revisar `FCKSM = CSDCMD` vs `FCKSM = CSECMD` en Práctica 1**
  - **Ubicación:**
    - [memoria_practicas.md](memoria_practicas.md#L37) (bloque común de Práctica 1, línea 37) y [memoria_practicas.md](memoria_practicas.md#L116-L120) (líneas 116–120)
    - [Codigos/Practica1/p1a1.c](Codigos/Practica1/p1a1.c#L28) vs [Codigos/Practica1/p1a2.c](Codigos/Practica1/p1a2.c#L28)
  - **Código actual en la memoria (línea 37):**
    ```c
    #pragma config FCKSM = CSDCMD           // Clock Switching Mode bits (Both Clock switching and Fail-safe Clock Monitor are disabled)
    ```
  - **Problema:** La sección común de *Inicialización y Configuración del Chip* de la Práctica 1 fija `FCKSM = CSDCMD` (conmutación de reloj deshabilitada), lo que solo es válido para el Apartado 1. En el Apartado 2 el código ejecuta `__builtin_write_OSCCONH(0x03);` / `__builtin_write_OSCCONL(0x01);` y espera en `while (OSCCONbits.COSC != 0b011);` para activar el PLL. Con `CSDCMD`, la conmutación de reloj está bloqueada y el programa se quedaría colgado en ese bucle (en `p1a2.c` sí está cambiado a `CSECMD`).
  - **Cambio sugerido:** Aclarar explícitamente en el Apartado 2 de la Práctica 1 que debe cambiarse la directiva a:
    ```c
    #pragma config FCKSM = CSECMD           // Clock Switching Mode bits (Clock switching is enabled, Fail-safe Clock Monitor is disabled)
    ```
    (o mostrar el pragma actualizado en dicho apartado).

---

## 2. Comentario desactualizado en `#pragma config FCKSM = CSECMD`

- [ ] **Actualizar el comentario de `FCKSM = CSECMD`**
  - **Ubicación:**
    - [memoria_practicas.md](memoria_practicas.md#L171) (Práctica 2, línea 171)
    - [Codigos/Practica1/p1a2.c](Codigos/Practica1/p1a2.c#L28), [Codigos/Practica2/p2a1.c](Codigos/Practica2/p2a1.c#L28), [Codigos/Practica2/p2a2.c](Codigos/Practica2/p2a2.c#L28)
  - **Código actual:**
    ```c
    #pragma config FCKSM = CSECMD           // Clock Switching Mode bits (Both Clock switching and Fail-safe Clock Monitor are disabled)
    ```
  - **Problema:** Al cambiar `CSDCMD` por `CSECMD` se dejó el comentario autogenerado anterior, que dice que *Clock switching* está deshabilitado cuando en realidad está habilitado (`CSECMD` = *Clock Switching Enabled, Fail-Safe Clock Monitor Disabled*).
  - **Cambio sugerido:**
    ```c
    #pragma config FCKSM = CSECMD           // Clock Switching Mode bits (Clock switching is enabled, Fail-safe Clock Monitor is disabled)
    ```

---

## 3. Comentarios plantilla sin rellenar (`XX` y `X`) en `init_clock_signal`

- [ ] **Sustituir los marcadores `XX` y `X` por los valores reales del PLL**
  - **Ubicación:**
    - [memoria_practicas.md](memoria_practicas.md#L111-L113) (Práctica 1, Apartado 2, líneas 111–113)
    - [memoria_practicas.md](memoria_practicas.md#L192-L194) (Práctica 2, Apartado 1, líneas 192–194)
    - [memoria_practicas.md](memoria_practicas.md#L261-L263) (Práctica 2, Apartado 2, líneas 261–263)
    - [Codigos/Practica1/p1a2.c](Codigos/Practica1/p1a2.c#L61-L63), [Codigos/Practica2/p2a1.c](Codigos/Practica2/p2a1.c#L61-L63), [Codigos/Practica2/p2a2.c](Codigos/Practica2/p2a2.c#L61-L63)
  - **Código actual:**
    ```c
    PLLFBDbits.PLLDIV = 63; // M = PLLDIV + 2 = XX -> PLLDIV = XX - 2 = XX
    CLKDIVbits.PLLPOST = 0; // N2 = X (Output/2)
    CLKDIVbits.PLLPRE = 0; // N1 = X (Input/2)
    ```
  - **Problema:** Quedaron las incógnitas `XX` y `X` de la plantilla original en los comentarios de los tres ejercicios que configuran el PLL.
  - **Cambio sugerido:**
    ```c
    PLLFBDbits.PLLDIV = 63; // M = PLLDIV + 2 = 65 -> PLLDIV = 65 - 2 = 63
    CLKDIVbits.PLLPOST = 0; // N2 = 2 (Output/2)
    CLKDIVbits.PLLPRE = 0;  // N1 = 2 (Input/2)
    ```

---

## 4. Nombres de funciones confusos o con errata

- [ ] **Renombrar `init_t1()` en Práctica 2, Apartado 2**
  - **Ubicación:**
    - [memoria_practicas.md](memoria_practicas.md#L279) y [memoria_practicas.md](memoria_practicas.md#L301) (líneas 279 y 301)
    - [Codigos/Practica2/p2a2.c](Codigos/Practica2/p2a2.c#L79) y [Codigos/Practica2/p2a2.c](Codigos/Practica2/p2a2.c#L102)
  - **Código actual:**
    ```c
    void init_t1()
    {
        ...
        T4CONbits.T32 = 1;
    ```
  - **Problema:** La función configura los timers 4 y 5 en modo de 32 bits, pero conserva el nombre `init_t1()` copiado del Apartado 1.
  - **Cambio sugerido:** Renombrar a `init_t45()` (o `init_timers_4_5()`).

- [ ] **Renombrar `init_c_clock_signal()` en Práctica 1, Apartado 1**
  - **Ubicación:**
    - [memoria_practicas.md](memoria_practicas.md#L54) y [memoria_practicas.md](memoria_practicas.md#L66) (líneas 54 y 66)
    - [Codigos/Practica1/p1a1.c](Codigos/Practica1/p1a1.c#L44) y [Codigos/Practica1/p1a1.c](Codigos/Practica1/p1a1.c#L57)
  - **Código actual:**
    ```c
    void init_c_clock_signal()
    ```
  - **Problema:** Hay una `c_` sobrante respecto al resto de ejercicios, donde la función se llama `init_clock_signal()`.
  - **Cambio sugerido:** Renombrar a `init_clock_signal(void)` por consistencia.

---

## 5. Cálculo y desviación en `PR1` y `PR4`/`PR5` (Práctica 2)

- [ ] **Revisar el valor de `PR5:PR4` para 5 s y documentar los cálculos de los timers**
  - **Ubicación:**
    - Práctica 2, Apartado 1: [memoria_practicas.md](memoria_practicas.md#L218) (`PR1 = 23400;`) y [Codigos/Practica2/p2a1.c](Codigos/Practica2/p2a1.c#L87)
    - Práctica 2, Apartado 2: [memoria_practicas.md](memoria_practicas.md#L288-L289) (`PR4 = 0xDC00;`, `PR5 = 0x0011;`) y [Codigos/Practica2/p2a2.c](Codigos/Practica2/p2a2.c#L88-L89)
  - **Análisis numérico** (con $F_{OSC} = 119{,}808\text{ MHz}$, $F_{CY} = F_{OSC}/2 = 59{,}904\text{ MHz}$ y preescalado `TCKPS = 0b11`, es decir $1:256$):
    $$f_{\text{tick}} = \frac{59{,}904 \times 10^6}{256} = 234\,000\text{ Hz}$$
    - **Apartado 1 (100 ms):** $234\,000 \times 0{,}1\text{ s} = 23\,400$ ciclos (si se cuenta de `0` a `PR1`, el periodo exacto es $(PR1 + 1)$ ciclos, es decir `23399`, aunque `23400` solo desvía $4{,}27\text{ }\mu\text{s}$).
    - **Apartado 2 (5 s):** $234\,000 \times 5\text{ s} = 1\,170\,000$ ciclos $= \text{0x0011DA50}$ (o $\text{0x0011DA4F}$ restando 1).
      - El código actual carga `PR5 = 0x0011` y `PR4 = 0xDC00`, lo que forma el valor de 32 bits `0x0011DC00` $= 1\,170\,432$ ciclos.
      - Eso supone un periodo de $\approx 5{,}00185\text{ s}$ (desviación de $+432$ ciclos $\approx +1{,}85\text{ ms}$).
  - **Cambio sugerido:**
    - Si buscas exactitud en el Apartado 2, usar `PR5 = 0x0011;` y `PR4 = 0xDA50;` (o `0xDA4F` teniendo en cuenta el `+1` del hardware, y `23399` en `PR1`).
    - Si prefieres dejar los valores tal y como se probaron en el laboratorio (para que coincidan exactamente con las capturas del osciloscopio), mantenerlos pero añadir una pequeña subsección de *Cálculo de parámetros del Timer* en la Práctica 2 (como hiciste con el PLL en la Práctica 1) explicando cómo salen `PR1` y `PR4`/`PR5`.

---

## 6. Limpieza y detalles menores en el código

- [ ] **Comentarios informales o pendientes de prueba**
  - En [memoria_practicas.md](memoria_practicas.md#L212) (`L212`) y [memoria_practicas.md](memoria_practicas.md#L281) (`L281`) aparece `//PROBLEMA SIMULADOR - no necesario` (también en [p2a1.c](Codigos/Practica2/p2a1.c#L81) y [p2a2.c](Codigos/Practica2/p2a2.c#L81)). Conviene eliminarlo o sustituirlo por un comentario técnico claro (por ejemplo, `// Inicialización del contador del timer`).
  - Además, en [Codigos/Practica2/p2a2.c](Codigos/Practica2/p2a2.c#L91) aparece `//FALTA ARREGLAR ESTO` (no se copió al Markdown, pero conviene limpiarlo en el `.c` tras revisar la configuración de `T5IP`/`T5IF`/`T5IE`).

- [ ] **Cabecera `// FICD` faltante en Práctica 1**
  - En [memoria_practicas.md](memoria_practicas.md#L17) (línea 17) falta el comentario `// FICD` antes de `#pragma config ICS = PGD1`, mientras que en Práctica 2 ([L150](memoria_practicas.md#L150)) y en todos los `.c` sí está presente.

- [ ] **Sangría irregular en la ISR del Timer 5**
  - En [memoria_practicas.md](memoria_practicas.md#L308) (línea 308) y [Codigos/Practica2/p2a2.c](Codigos/Practica2/p2a2.c#L109), la línea `     LATBbits.LATB8 = !LATBbits.LATB8;` tiene 5 espacios de sangría en lugar de 4.

- [ ] **Consistencia entre escritura en `PORTBbits.RB8` vs `LATBbits.LATB8`**
  - Práctica 1 Apartado 1 ([L72](memoria_practicas.md#L72)), Práctica 1 Apartado 2 ([L137](memoria_practicas.md#L137)) y Práctica 2 Apartado 1 ([L237](memoria_practicas.md#L237)) escriben en `PORTBbits.RB8 = !LATBbits.LATB8;`.
  - Práctica 2 Apartado 2 ([L308](memoria_practicas.md#L308)) escribe en `LATBbits.LATB8 = !LATBbits.LATB8;`.
  - En la familia dsPIC33 la buena práctica recomendada para salidas digitales es escribir siempre sobre el registro latch (`LATBbits.LATB8`) para evitar problemas de *Read-Modify-Write* (RMW). Conviene unificarlo o comentarlo brevemente.

- [ ] **Diferencias menores entre el Markdown y los `.c` (`return 0;`)**
  - En [p1a1.c](Codigos/Practica1/p1a1.c#L67), [p1a2.c](Codigos/Practica1/p1a2.c#L90) y [p2a1.c](Codigos/Practica2/p2a1.c#L104), `main()` incluye `return 0;` al final (inalcanzable tras `while(1)`), mientras que en [memoria_practicas.md](memoria_practicas.md) se omitió en todos los `main()`. No es un error funcional, pero conviene mantener el mismo criterio si el código de la memoria debe ser idéntico al de `Codigos/`.

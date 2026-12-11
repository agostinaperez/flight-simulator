# Flight Simulator

Simulador de vuelo con circuito de navegación, Agostina Pérez López, 2026

## Dependencias

Las dependencias distribuidas con el proyecto se guardan bajo `third_party/`: GLAD, FastNoiseLite y stb_image. GLFW, GLM, GCC y Make se instalan en el entorno MSYS2 MINGW64 usando `scripts/setup-msys2.sh`; el manifiesto esta en
`dependencies/msys2-packages.txt`. El script omite los paquetes ya instalados.

Desde una terminal MSYS2 MINGW64, ejecutar:

```bash
bash scripts/setup-msys2.sh
```

OpenGL se provee mediante el driver de Windows. El FDM `dlfdm` esta integrado desde `libs/dlfdm/`; se conserva su codigo y licencia MIT originales. No depende de GLFW ni de OpenGL.

### Controles

- `W` / `S`: cabeceo (W sube el morro, S lo baja).
- `A` / `D`: alabeo mediante los alerones.
- Flecha izquierda / derecha: timon de direccion.
- Flecha arriba / abajo: aumentar o reducir potencia (recorre todo el rango en aproximadamente un segundo; la velocidad del avion cambia gradualmente).
- `Espacio`: pausar o reanudar la simulacion.
- Mouse izquierdo y arrastre: orbitar la camara alrededor del avion.
- Mouse derecho y arrastre: acercar o alejar la camara.
- `C`: alternar entre las tres vistas (orbital, persecucion, cabina).
- `F`: alternar el modo de dibujo en alambre.
- `Escape`: cerrar la ventana.

Los mandos de las superficies se auto-centran hacia el trim al soltar la tecla; la potencia se mantiene donde se la dejo. El elevador y el timon recorren 30°/s, y los alerones 45°/s, dentro de los rangos definidos por los parametros de la aeronave. El retorno es proporcional a la diferencia con el trim (equivalente al 10% por cuadro a 60 Hz), pero independiente de la tasa de cuadros. La telemetria de altitud, velocidad, pitch, roll, potencia, vista activa y progreso del circuito aparece en el titulo de la ventana y en la consola.

## Camara: tres vistas

La camara tiene tres modos que se alternan con la tecla `C`:

- Orbital: gira alrededor del avion; el mouse izquierdo orbita y el derecho acerca o aleja.
- Persecucion: sigue al avion desde atras y arriba, montada sobre su
  orientacion, de modo que acompania los bancos y el loop.
- Cabina: se coloca en el ojo del piloto, mirando al morro, solidaria con la actitud del FDM.

El mouse solo afecta a la vista orbital; las otras dos quedan fijas a la
aeronave. Al redimensionar la ventana la proyeccion se recalcula en las tres vistas por igual.

## HUD

El HUD dibuja los instrumentos sobre la escena, actualizados en cada cuadro con los datos del FDM:

- Actitud: escalera de cabeceo (barras que se mueven con el cabeceo y rotan con el alabeo), simbolo de referencia fijo y arco de alabeo (escala de banqueo).
- Velocidad: cinta vertical a la izquierda con marcas y lectura numerica (m/s).
- Altitud: cinta vertical a la derecha con marcas y lectura numerica (m), más la velocidad vertical.
- Rumbo: lectura numerica centrada arriba.
- Navegacion: un rombo sobre la linea del horizonte marca hacia donde queda la proxima puerta (izquierda/derecha del morro) y, bajo el rumbo, se lee la distancia y la demora en grados (`PROX NNNN M +NN`).

Los instrumentos se dibujan por instancias (una sola llamada para todas las líneas y otra para todo el texto), el texto usa una fuente bitmap 5x7 embebida (en un atlas) y los bordes se desvanecen con mezcla de colores. El HUD se dibuja en una segunda pasada con proyeccion ortografica en pixeles, siempre por encima de la escena.

## Circuito y checkpoints

El circuito de navegación tiene cinco checkpoints visibles distribuidos alrededor de la posición inicial. Hay que atravesarlos en orden:

- Cada puerta mira a la siguiente, cerrando una vuelta completa.
- La puerta por la que hay que pasar se marca en verde; las ya pasadas quedan violeta y las futuras amarillo. Al pasar una, su color cambia y el siguiente objetivo queda verde.
- El cruce se detecta contra el plano de la puerta y cuando el avion pasa de un lado al otro dentro de un paso del FDM, cruzo el plano. Solo cuenta como atravesada si el punto de cruce quedo DENTRO de la abertura.
- Atravesar una puerta que no es la siguiente (fuera de orden) o pasar por el costado no avanza el circuito.

El HUD muestra continuamente `CHECKPOINT N/5` y confirma `CIRCUITO COMPLETO` al terminar; el progreso también aparece en el título de la ventana y cada cruce se informa en la consola. La detección y el orden viven en `src/common/Circuit.{h,cpp}` (CPU puro); los marcos visuales en `src/common/CircuitVisual.cpp`.

## Minimapa

En la zona inferior izquierda, el minimapa muestra el circuito desde arriba: los checkpoints usan sus colores de estado y el avion aparece como una flecha que indica su rumbo. La vista encuadra el circuito y la posicion actual del avion; el norte (-Z) queda hacia arriba. Está separado de la cinta de velocidad para mantener legibles ambos elementos.

## Contacto con el terreno

En cada paso fijo se compara la posición del avión con la misma superficie triangular que se dibuja. Si la envolvente del modelo toca el relieve, se corrige la posición para mantenerlo por encima y se elimina la componente de velocidad
que apunta hacia abajo; la velocidad de ascenso se conserva. El despeje depende de la orientación, usando la caja envolvente del avión para que las alas y la cola tampoco atraviesen el suelo al inclinarse. Esta es una restricción de contacto sencilla, no un modelo de tren de aterrizaje, rebote o daño.

## Compilar y ejecutar

### Ubuntu

Instalar las herramientas de compilacion y las bibliotecas de desarrollo:

```bash
sudo apt update
sudo apt install build-essential make libglfw3-dev libglm-dev libgl1-mesa-dev
```

Desde la raiz del proyecto, compilar y ejecutar:

```bash
make
make run
```

Para compilar y ejecutar las pruebas de integracion:

```bash
make test
```

Para borrar los archivos generados:

```bash
make clean
```

El simulador requiere un entorno grafico y un driver compatible con OpenGL 4.6.

### Windows (MSYS2 MINGW64)

Desde la raiz del proyecto:

```bash
mingw32-make
mingw32-make run
mingw32-make test
mingw32-make clean
```

`make test` comprueba la conversion NED/OpenGL, los limites y pausa de mandos, la respuesta del FDM al aleron y al elevador, el contacto sobre la triangulacion del terreno, la estabilidad del trim durante 60 segundos, las tres vistas de camara (orbital, persecucion y cabina, incluido el redimensionado), la fuente y geometria del HUD, el circuito (deteccion de cruces validos, fuera de orden y pasadas por el costado).
Las dependencias de terceros se documentan en `third_party/README.md`; la dependencia `dlfdm` conserva su propio README y licencia en `libs/dlfdm/`.

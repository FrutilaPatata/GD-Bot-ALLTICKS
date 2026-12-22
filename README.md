# GD-Bot

Mod experimental para **Geometry Dash 2.2091 / Geode 6.1.0, Windows de 64 bits**
(tambien como destino para el juego ejecutado con Proton en Linux).
Busca secuencias de clics de salto en niveles clasicos y exporta cada solucion de 0% a 100%
en **SLC v3**, el formato publicado por [Silicate Bot](https://github.com/silicate-bot/slc).

Incluye un modo de addon complementario para **Silicate 1.1.5 o posterior**.
La dependencia es opcional y el paquete conserva el nombre `fp.gd-bot.geode`.

## Uso

1. Compila e instala `fp.gd-bot.geode` en `Geometry Dash/geode/mods/`.
2. En los ajustes de GD-Bot configura **Maximum ticks per attempt** para cubrir
   el nivel. Deja **Maximum attempts** en **0** para no limitar la busqueda.
   Para P2 independiente activa **Independent player 2 inputs**.
3. Entra a un nivel clasico, abre pausa y pulsa **Start GD-Bot**.
4. El bot reinicia desde el principio, ensaya entradas y vuelve a empezar al morir.
5. Cada vez que completa el nivel, repite esa solucion para verificarla, la
   exporta y sigue probando otras secuencias. No se detiene en la primera.
6. Termina al agotar el arbol del horizonte, alcanzar el limite de intentos
   (si lo configuraste), o al pulsar **Stop GD-Bot** desde pausa. Solo cuando
   agota todas las combinaciones del horizonte muestra **GD-Bot: Done!**, con
   el numero de archivos exportados. Alcanzar el limite de intentos indica que
   la busqueda esta incompleta.

Cada busqueda guarda sus archivos en `replays/level-ID-FECHA/`, dentro de la
carpeta de guardado del mod cuando no se exporta a Silicate, con nombres `Nombre del nivel #1.slc`,
`Nombre del nivel #2.slc`, etc. Los caracteres que Windows no admite en nombres
de archivo se sustituyen por `_`. Cada archivo contiene una secuencia completa y
verificada del 0% al 100%. Abre la carpeta de guardado desde la ficha del mod
en Geode. El log tambien muestra cada ruta completa. Las notificaciones
indican cuantas soluciones se han exportado.

## Addon para Silicate

1. Instala y activa Silicate junto con `fp.gd-bot.geode`.
2. Deja **Export to Silicate** activado en los ajustes de GD-Bot.
3. Antes de buscar, desactiva la reproduccion, grabacion y asistentes de entrada
   de Silicate, y usa 240 TPS. GD-Bot controla los clics durante la busqueda.
4. Inicia la busqueda desde pausa. Si Silicate esta cargado, se exporta
   directamente a su carpeta persistente `peony.silicate/replays/`.
5. Al terminar o detener la busqueda, abre el menu de replays de Silicate y
   carga el `.slc` que quieras reproducir.

Los archivos se guardan directamente en esa carpeta para que puedan cargarse
como otros replays. Se usa el primer numero disponible: si ya existe
`Nombre del nivel #1.slc`, se prueba con `#2`, etc. Los archivos existentes se
conservan. Si Silicate no esta cargado, o desactivas **Export to Silicate**,
se usa la carpeta propia de GD-Bot.

La deteccion usa el ID `peony.silicate` y la API publica de directorios de
Geode. La carpeta se comprobo en el paquete instalado de Silicate 1.1.5.
La integracion es por archivos SLC; no se ha encontrado una API publica para
controlar Silicate desde otro mod. Por eso no se incrustan botones en su UI,
no se cambian sus ajustes ni se activa la reproduccion automaticamente.
La [web de Silicate](https://silicate.dev/) indica que su codigo ya no esta
disponible publicamente.

El mod usa modo de prueba durante la busqueda y omite el guardado normal de
completado. Al detenerse reinicia el intento y restaura el modo anterior.
Los clics manuales quedan bloqueados mientras el bot controla el nivel.

## Que explora

En cada tick de fisica puede soltar o mantener salto: las transiciones generan
los eventos de presionar/soltar. Con P2 independiente habilitado explora las
cuatro combinaciones de estado de ambos jugadores. Mantener un boton no genera
clics repetidos.

La busqueda recorre el arbol en profundidad, vuelve a simular cada prefijo desde
el inicio y descarta las continuaciones de un prefijo que ya murio o completo
el nivel. Las entradas posteriores al primer completado no forman otra
solucion de 0% a 100%. No usa
noclip ni un simulador aproximado de colisiones. Los reinicios se hacen al final
del lote de fisica para evitar reiniciar dentro de una colision.

Hay **2^N** secuencias posibles de N ticks, o **4^N** con dos jugadores.
Los valores iniciales son 2400 ticks (10 segundos) y **0 intentos como limite
(sin limite)**. Aumenta los ticks si el nivel necesita mas de 10 segundos.
Un limite de intentos mayor que 0 permite detenerse antes de agotar el arbol;
alcanzar un limite no demuestra que el nivel sea imposible ni que ya se hayan
exportado todas sus soluciones. Las verificaciones no cuentan como nuevos
intentos de busqueda. Puede ser extremadamente lento y producir muchisimos
archivos; no hay aceleracion ni checkpoints. Detener la busqueda conserva los
archivos exportados, pero no guarda la posicion para reanudarla.

Requiere pasos de **1/240 segundos**, sin half ticks, TPS bypass ni otros mods
que alteren las entradas o la fisica. Si recibe otro paso, se detiene.
No admite platformer, practica ni Start Pos. El seed de replays se fija en 0;
la poda depende de que el nivel se comporte igual en cada reinicio. Los niveles
con aleatoriedad externa u otros mods pueden invalidar esa suposicion.

## Compilar

Necesitas CMake 3.28+, Git, Geode CLI, SDK 6.1.0 y el compilador de Windows
compatible con ese SDK. Sigue la [configuracion de Geode](https://docs.geode-sdk.org/).
En una terminal de desarrollo configurada para Windows:

```sh
cmake -S . -B build -DGEODE_TARGET_PLATFORM=Win64
cmake --build build --config Release
```

`GEODE_SDK` debe apuntar a tu instalacion del SDK. CMake descarga la biblioteca
SLC, fijada al commit `56ca7e8e088ce3617ddab2fc606ee954bafc9d45`.
Solo se ajusta una inclusion de `<print>` para que dependa de `SLC_INSPECT`;
el codigo de serializacion no se cambia. No se incluye codigo de terceros en
este repositorio.

Tambien hay un workflow de GitHub Actions que prueba el nucleo y compila para
Windows; el paquete queda en el artefacto `GD-Bot-Windows`. El workflow aun no
se ha ejecutado desde este entorno.

## Validacion local

Las pruebas del nucleo funcionan en Linux sin instalar Geode:

```sh
cmake -S . -B build-tests -DGDBOT_TESTS_ONLY=ON -DCMAKE_BUILD_TYPE=Debug
cmake --build build-tests --parallel 2
ctest --test-dir build-tests --output-on-failure
```

Comprueban la enumeracion exhaustiva de arboles pequenos para uno y dos
jugadores, la recoleccion de todas las soluciones frente a un recorrido
independiente (incluyendo completados tempranos y reinicios de verificacion),
la poda de prefijos y un round trip con el lector oficial SLC v3,
incluidos tick 0, entradas simultaneas de P1/P2 y liberacion final de botones.
Tambien comprueban la escritura y lectura del archivo exportado, y la
numeracion de multiples replays conservando los archivos que ya existian.

**Estado:** esas pruebas pasaron localmente con GCC 13. Los hooks de Geode no
han sido compilados ni probados dentro del juego en este entorno. La lectura
con la biblioteca oficial verifica el formato; aun falta comprobar la
reproduccion con la version concreta de Silicate que uses.

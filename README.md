# runik-vision-plugin

Plugin para [Runik](https://github.com/nextsigner/runik) que **reconoce objetos con la cámara** en las apps hechas
en QML. Sirve para orientar a personas no videntes, diciendo qué hay adelante, y para vigilar un lugar con el
celular o con una cámara de red. Todo se procesa en el celular: las imágenes no salen de ahí y no necesita internet.

Runik es una aplicación de Android que abre apps hechas en QML desde GitHub. Este plugin está escrito en
C++ y Runik lo descarga y lo carga mientras funciona: no va dentro de la APK.

## Probarlo

1. **Instalar Runik** desde [Runik Releases](https://github.com/nextsigner/runik/releases/latest):
   - `..._arm64-v8a.apk`: celulares de 64 bits, casi todos los actuales.
   - `..._armeabi-v7a.apk`: equipos de 32 bits. Reconocen más lento.
2. Abrir Runik, escribir `https://github.com/nextsigner/runik-vision-plugin` y tocar **Actualizar**. Son unos 25 MB.
3. Elegir:
   - **Orientarme**: va diciendo lo que aparece, de qué lado y si está cerca. **¿Qué hay?** lo repite cuando se
     quiera. **Buscar un objeto** guía hacia una silla, una taza o una mochila, y vibra cuando está al frente.
   - **Vigilar**: avisa con voz y vibración cuando aparece una persona, un vehículo o un animal, en toda la imagen o en
     una zona, y guarda una foto en `Documents/Vigilancia` (quedan las últimas 500).

Si en Runik está elegido el modo para no videntes, las opciones se escuchan al pasar un dedo y se eligen con doble
toque lento. También funciona con TalkBack.

### Cámara de red

Copiar la dirección de la cámara, por ejemplo `rtsp://usuario:clave@192.168.1.50:554/stream1`, y en **Vigilar >
Cámara** elegir pegarla. La dirección exacta depende de la marca y queda guardada en el celular, con su clave.

## Límites: leer antes de usarlo para caminar

- **Se equivoca**: puede no ver algo, o confundirlo. **No reemplaza al bastón ni al perro guía, y no sirve para
  decidir cruzar una calle.**
- **No reconoce escalones, pozos, cordones, vidrios, postes, puertas ni paredes.** Solo conoce 80 objetos comunes.
- "Cerca" y "lejos" son una estimación por el tamaño en la imagen, no una medida.
- No dice quién es una persona, no lee textos y no distingue el color de un semáforo.
- Vigilando, la app tiene que quedar abierta y con la pantalla encendida (se puede oscurecer): Android no deja usar la
  cámara en segundo plano. Conviene dejar el celular enchufado.
- Avisa en ese celular. No manda mensajes a otro ni reemplaza a una alarma.

## Usarlo en una app

```qml
import QtQuick
import QtMultimedia

Window {
    id: app
    visible: true
    width: 540; height: 960
    color: "black"
    property var vision: null

    Component.onCompleted: {
        if (plugins.cargar("runik-vision-plugin")) { crear(); return }
        plugins.instalado.connect(function (nombre, ok, error) {
            if (nombre !== "runik-vision-plugin") return
            if (ok) crear(); else console.log(error)
        })
        plugins.instalar("runik-vision-plugin")
    }
    function crear() {
        vision = Qt.createQmlObject("import runik.Vision; Vision { orientar: true }", app)
        vision.videoSink = salida.videoSink
        vision.decir.connect(function (texto) { accesibilidad.decir(texto) })
        vision.pedirCamara()
    }
    CaptureSession {
        camera: Camera { active: app.vision !== null && app.vision.camara === 1 }
        videoOutput: salida
    }
    VideoOutput { id: salida; anchors.fill: parent }
}
```

El `import` va dentro de `createQmlObject`, después de cargar el plugin: si está arriba del archivo, la app no abre.
Con un `MediaPlayer` en lugar de la cámara funciona igual, siempre que **ningún objeto de QtMultimedia** (ni
`MediaPlayer`, ni `VideoOutput`, ni `MediaDevices`) se cree antes de cargar el plugin, por ejemplo poniéndolos en un `Loader`. Al
cargarse, le pide a Qt que decodifique los videos con el procesador, porque los que decodifica la placa no se pueden
analizar. Un ejemplo con varias cámaras a la vez es [ipcam](https://github.com/nextsigner/ipcam).

| Propiedad | Qué es |
|---|---|
| `videoSink` | El `videoSink` del `VideoOutput` que se analiza |
| `activo` | En `false` no analiza |
| `modelo` | `"preciso"` o `"rapido"` |
| `porSegundo` | Cuántas imágenes analiza por segundo (3). Más gasta más batería |
| `umbral` | Certeza mínima, de 0 a 1 (0.4). Más alto se equivoca menos pero se pierde cosas |
| `soloHabituales` | `true`: ignora los que casi nunca hay y se confunden, como barriletes y esquíes |
| `objetos` | Lo que se ve: `id`, `nombre`, `grupo`, `confianza`, `x`, `y`, `ancho`, `alto` (de 0 a 1), `lado`, `cercania` |
| `movimiento` | Parte de la imagen que cambió, de 0 a 1 |
| `luz` | Promedio de luz de la imagen, de 0 a 255. Cerca de 0: el canal no tiene cámara |
| `milisegundos` | Lo que tardó el último análisis |
| `camara` | Permiso: 0 sin pedir, 1 permitido, 2 negado |
| `preparado`, `error` | Si ya cargó el modelo, y qué falló |
| `orientar` | `true`: emite `decir(texto)` con lo que va apareciendo |
| `buscar` | Nombre de un objeto: `decir(texto)` guía hacia él. Los nombres están en `nombres()` |
| `centrado` | El objeto buscado está al frente |
| `vigilar` | `true`: emite `alarma(nombre, objeto, foto)` |
| `avisarPor` | Lista con `"personas"`, `"vehiculos"`, `"animales"`, `"todo"` o nombres sueltos, como `"mochila"` |
| `zona` | `Qt.rect(x, y, ancho, alto)`, de 0 a 1 |
| `areas` | Lista de áreas `[x, y, ancho, alto]`, de 0 a 1: solo avisa por lo que está en alguna. Vacía: en toda la zona |
| `soloEnMovimiento` | `true`: solo avisa por lo que cambia de lugar, no por un auto estacionado o alguien quieto |
| `ahorrar` | `true`: si no se mueve nada en la imagen, no busca objetos. Para varias cámaras a la vez |
| `pantallaAncha` | `true`: las fotos que llegan angostas se guardan en 16:9. También está en `Grabador` |
| `etiqueta` | Se agrega al nombre de la foto, por ejemplo el de la cámara |
| `carpetaFotos` | Dónde guardar las fotos de las alarmas. Vacío: no guarda |

Funciones: `describir()` devuelve lo que se ve en palabras, `pedirCamara()`, `nombres()` y
`analizarArchivo(ruta)`, que reconoce una foto y responde con `archivoListo(objetos, texto)`.

### Grabar una cámara de red

```qml
grabador = Qt.createQmlObject("import runik.Vision; Grabador { }", app)
grabador.fuente = "rtsp://..."
grabador.terminado.connect(function (archivo) { console.log(archivo) })
grabador.fallo.connect(function (error) { console.log(error) })
grabador.grabar("/sdcard/Documents/video.mp4")   // y después: grabador.detener()
```

Abre su propia conexión a la cámara y graba en MP4, sin sonido. Empieza con la primera imagen, uno o dos segundos después de
pedirlo: `estado` pasa por `"abriendo"`, `"grabando"` y `"cerrando"`, y `segundos` dice cuánto va. El archivo está completo recién
con la señal `terminado`.

## Compilar

En la PC, con el mismo Qt que Runik (6.11.1), git y cmake:

```sh
git clone https://github.com/nextsigner/runik-vision-plugin
cd runik-vision-plugin
sh compilar.sh
git add lib && git commit -m "Plugin compilado" && git push
```

La primera vez baja y compila [ncnn](https://github.com/Tencent/ncnn), y tarda varios minutos por arquitectura.

## Cómo está hecho

ncnn corre la red NanoDet, que encuentra los objetos en cada imagen. El plugin los sigue de una imagen a la otra y
solo cuenta los que se repiten, para no avisar por un error suelto. No usa OpenCV: lo único que haría falta de ahí,
achicar imágenes y medir movimiento, está en `src/imagen.h`.

## Runik Linux

También está compilado para Runik Linux (Alpine 3.24, `linux-x86_64`). Funciona igual que en Android, con una cámara USB. La primera compilación baja y compila ncnn.

Se compila dentro de Alpine 3.24 con `sh compilar_linux.sh`. No sirve para Ubuntu ni otras distribuciones con glibc.

## Licencias

- [ncnn](https://github.com/Tencent/ncnn), de Tencent: BSD de 3 cláusulas.
- Modelos [NanoDet](https://github.com/RangiLyu/nanodet), de RangiLyu: Apache 2.0. Ver [modelos/README.md](modelos/README.md).

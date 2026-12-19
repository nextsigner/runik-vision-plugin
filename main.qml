import QtQuick
import QtCore
import QtMultimedia
import Qt.labs.folderlistmodel

// Reconocimiento de objetos para orientarse o para vigilar. Abrir este repositorio con Runik (Actualizar)
// descarga la última versión del plugin y la carga.
// Una sola GUI: texto arriba y hasta 7 opciones de lado a lado, "Volver" siempre última.
//  - Con el modo para no videntes de Runik: al pasar un dedo dice lo que hay y el doble toque elige.
//  - Con TalkBack: gestos de TalkBack.   - Si no: un toque elige.
Window {
    id: app
    visible: true
    width: 540
    height: 960
    visibility: Qt.platform.os === 'android' ? Window.FullScreen : Window.Windowed
    title: "Visión"
    color: 'black'

    readonly property string nombrePlugin: "runik-vision-plugin"
    readonly property int msDobleToque: 1200      // igual que en paula-fitness
    readonly property int fs: Math.min(width, height) * 0.06
    readonly property bool hayTalkback: typeof accesibilidad !== 'undefined' && accesibilidad.talkback === true
    readonly property bool explorar: runik.noVidente && !hayTalkback
    property var v: null                          // el plugin
    property string pagina: 'inicio'
    property int hoja: 0
    property int marcada: -1                      // lo último que se dijo: 0 el texto, 1 en adelante las opciones
    property string mensaje: "Preparando el reconocimiento..."
    property bool linterna: false
    property bool vigilando: false
    property string foto: ''
    property int alertas: 0
    property double calladoHasta: 0               // mientras se lee otra cosa, la guía espera
    property bool avisoDado: false

    readonly property bool conCamara: pagina === 'orientar' || pagina === 'buscando' || pagina === 'vigilar'
    readonly property bool deRed: pagina === 'vigilar' && cfg.camaraRed
    readonly property string carpetaFotos: '' + StandardPaths.writableLocation(StandardPaths.DocumentsLocation) + '/Vigilancia'

    // El modo elegido en Runik (Main.qml, Settings "apps")
    Settings { id: runik; property bool noVidente: false }
    Settings {
        id: cfg
        category: 'runik_vision'
        property bool hablarSolo: true
        property string avisar: 'personas'
        property int zona: 0
        property bool camaraRed: false
        property string direccion: ''
        property bool oscura: true
    }
    readonly property var avisos: [
        { n: 'personas', l: ['personas'] }, { n: 'personas y vehículos', l: ['personas', 'vehiculos'] },
        { n: 'personas y animales', l: ['personas', 'animales'] }, { n: 'cualquier objeto', l: ['todo'] }]
    readonly property var zonas: [
        { n: 'toda la imagen', r: Qt.rect(0, 0, 1, 1) }, { n: 'mitad izquierda', r: Qt.rect(0, 0, 0.5, 1) },
        { n: 'mitad derecha', r: Qt.rect(0.5, 0, 0.5, 1) }, { n: 'centro', r: Qt.rect(0.25, 0, 0.5, 1) },
        { n: 'mitad de abajo', r: Qt.rect(0, 0.5, 1, 0.5) }]
    // Lo que más sirve encontrar, primero
    readonly property var buscables: ['silla', 'persona', 'sillón', 'mesa', 'cama', 'celular', 'taza o vaso', 'botella', 'mochila', 'cartera',
                                      'control remoto', 'inodoro', 'heladera', 'notebook', 'libro', 'paraguas', 'auto', 'colectivo',
                                      'semáforo', 'banco', 'perro', 'gato', 'bicicleta', 'televisor', 'reloj', 'valija']

    Component.onCompleted: Qt.callLater(cargar)
    Component.onDestruction: if (typeof dispositivo !== 'undefined') { dispositivo.pantallaEncendida = false; dispositivo.brillo(-1) }
    onClosing: (c) => { if (pagina !== 'inicio') { c.accepted = false; atras() } }

    function cargar() {
        if (typeof dispositivo !== 'undefined' && typeof dispositivo.orientacion === 'function') dispositivo.orientacion('vertical')
        if (typeof plugins === 'undefined') { avisar("Esta versión de Runik no carga plugins. Hay que instalar la APK nueva."); return }
        if (!plugins.cargar(nombrePlugin)) { avisar(plugins.error); return }
        let nuevo = null
        try {
            nuevo = Qt.createQmlObject('import runik.Vision; Vision { activo: false }', app, 'vision')
        } catch (e) { avisar("No se pudo iniciar el plugin: " + e); return }
        medios.active = true
        nuevo.videoSink = salida.videoSink
        nuevo.carpetaFotos = carpetaFotos
        nuevo.preparadoChanged.connect(function () { if (nuevo.preparado) { mensaje = ''; if (pagina === 'inicio') tDecir.restart() } })
        nuevo.errorChanged.connect(function () { if (nuevo.error !== '') avisar(nuevo.error) })
        nuevo.decir.connect(function (t) {
            if (pagina === 'orientar' && !cfg.hablarSolo) return
            if (Date.now() < calladoHasta) return
            hablar(t)
        })
        nuevo.objetosChanged.connect(function () {
            // Buscando: un toquecito mientras está al frente
            if (pagina === 'buscando' && nuevo.centrado && typeof dispositivo !== 'undefined') dispositivo.vibrar(60)
        })
        nuevo.alarma.connect(function (nombre, objeto, ruta) {
            alertas++
            hablar("Atención: " + nombre)
            if (typeof dispositivo !== 'undefined') dispositivo.vibrar(800)
        })
        nuevo.camaraChanged.connect(function () { if (nuevo.camara !== 1) avisar("Falta el permiso de la cámara") })
        v = nuevo
    }
    function hablar(t) {
        if (typeof accesibilidad === 'undefined' || t === '') return
        if (hayTalkback) accesibilidad.anunciar(t)
        else accesibilidad.decir(t)
    }
    // Lo lee siempre quien usa la voz. A los demás les alcanza con verlo.
    function leer(t) {
        calladoHasta = Date.now() + 800 + t.length * 65
        if (runik.noVidente || hayTalkback) hablar(t)
    }
    function avisar(t) { mensaje = t; leer(t) }

    // ---------- Navegación ----------
    function ir(p) {
        mensaje = ''
        if (p === pagina) decirTodo()
        else pagina = p
    }
    onPaginaChanged: {
        hoja = 0
        marcada = -1
        if (!v) return
        if (pagina !== 'vigilar') vigilando = false
        if (!conCamara) linterna = false
        v.orientar = pagina === 'orientar'
        if (pagina !== 'buscando') v.buscar = ''
        if (conCamara && !deRed && v.camara === 0) v.pedirCamara()
        tDecir.restart()
    }
    onVigilandoChanged: {
        v.avisarPor = avisos.find(function (a) { return a.n === cfg.avisar }).l
        v.zona = zonas[cfg.zona].r
        v.vigilar = vigilando
        if (vigilando) alertas = 0
    }
    readonly property bool analizar: conCamara && (pagina !== 'vigilar' || vigilando)
    onAnalizarChanged: if (v) v.activo = analizar
    onConCamaraChanged: if (typeof dispositivo !== 'undefined') dispositivo.pantallaEncendida = conCamara
    readonly property bool oscurecer: vigilando && cfg.oscura && quieto.pasado
    onOscurecerChanged: if (typeof dispositivo !== 'undefined') dispositivo.brillo(oscurecer ? 0.02 : -1)
    Timer {
        id: quieto
        property bool pasado: false
        interval: 15000
        running: app.vigilando
        onTriggered: pasado = true
        onRunningChanged: if (!running && !app.vigilando) pasado = false
        function tocaron() { pasado = false; restart() }
    }
    function atras() { const f = contenido.volver; if (f) f() }
    function nombreFecha(archivo) {     // alerta_2026-12-19_01-45-10_persona.jpg
        const m = /^alerta_\d+-(\d+)-(\d+)_(\d+)-(\d+)-\d+_(.+)\.jpg$/.exec(archivo)
        return m ? m[5].replace(/-/g, ' ') + ', ' + parseInt(m[2]) + '/' + parseInt(m[1]) + ' a las ' + m[3] + ':' + m[4] : archivo
    }

    readonly property var contenido: armar()
    function armar() {
        const o = []
        const mas = function (t, f) { o.push({ t: t, f: f }) }
        const a = function (p) { return function () { ir(p) } }
        const lista = v !== null && v.preparado
        if (pagina === 'orientar') {
            mas('¿Qué hay?', function () { leerSiempre(v.describir()) })
            mas('Buscar un objeto', a('buscar'))
            mas('Hablar solo: ' + (cfg.hablarSolo ? 'sí' : 'no'), function () { cfg.hablarSolo = !cfg.hablarSolo; leer(cfg.hablarSolo ? 'Sí, va diciendo lo que aparece' : 'No, solo cuando preguntes') })
            mas('Linterna: ' + (linterna ? 'sí' : 'no'), function () { linterna = !linterna; leer('Linterna: ' + (linterna ? 'prendida' : 'apagada')) })
            return { texto: 'Orientarme', opciones: o, volver: a('inicio') }
        }
        if (pagina === 'buscar') {
            buscables.forEach(function (n) { mas(n.charAt(0).toUpperCase() + n.slice(1), function () { ir('buscando'); v.buscar = n }) })
            return { texto: '¿Qué buscamos?', opciones: o, volver: a('orientar') }
        }
        if (pagina === 'buscando') {
            mas('Buscar otra cosa', a('buscar'))
            mas('Linterna: ' + (linterna ? 'sí' : 'no'), function () { linterna = !linterna; leer('Linterna: ' + (linterna ? 'prendida' : 'apagada')) })
            return { texto: 'Buscando: ' + (v ? v.buscar : '') + '. Movete despacio. Vibra cuando está al frente.', opciones: o, tVolver: 'Dejar de buscar', volver: a('orientar') }
        }
        if (pagina === 'vigilar') {
            mas(vigilando ? 'DETENER' : 'EMPEZAR A VIGILAR', function () {
                if (!vigilando && cfg.camaraRed && cfg.direccion === '') { avisar('Primero elegí la cámara de red'); return }
                vigilando = !vigilando
                mensaje = ''
                leer(vigilando ? 'Vigilando. Dejá el celular fijo, apuntando al lugar.' : 'Vigilancia detenida')
            })
            if (!vigilando) {
                mas('Avisar por: ' + cfg.avisar, function () {
                    const i = avisos.findIndex(function (x) { return x.n === cfg.avisar })
                    cfg.avisar = avisos[(i + 1) % avisos.length].n
                    leer(cfg.avisar)
                })
                mas('Zona: ' + zonas[cfg.zona].n, function () { cfg.zona = (cfg.zona + 1) % zonas.length; leer(zonas[cfg.zona].n) })
                mas('Cámara: ' + (cfg.camaraRed ? 'de red' : 'del celular'), a('camara'))
                mas('Oscurecer la pantalla: ' + (cfg.oscura ? 'sí' : 'no'), function () { cfg.oscura = !cfg.oscura; leer(cfg.oscura ? 'sí' : 'no') })
            }
            mas('Alertas guardadas', a('alertas'))
            return { texto: vigilando ? 'Vigilando' + (alertas > 0 ? '. Alertas: ' + alertas : '') : 'Vigilar', opciones: o, volver: a('inicio') }
        }
        if (pagina === 'camara') {
            mas('La del celular', function () { cfg.camaraRed = false; ir('vigilar') })
            mas('Cámara de red: pegar la dirección que copiaste', function () {
                const d = (typeof clipboard !== 'undefined' ? '' + clipboard.getText() : '').trim()
                if (!/^(rtsp|rtsps|https?):\/\//i.test(d)) { avisar('Lo que copiaste no es una dirección de cámara. Empieza con rtsp'); return }
                cfg.direccion = d
                cfg.camaraRed = true
                ir('vigilar')
            })
            if (cfg.direccion !== '') mas('La última cámara de red', function () { cfg.camaraRed = true; ir('vigilar') })
            return { texto: '¿Con qué cámara?', opciones: o, volver: a('vigilar') }
        }
        if (pagina === 'alertas') {
            for (let i = 0; i < Math.min(fotos.count, 50); i++) {
                const n = fotos.get(i, 'fileName')
                mas(nombreFecha(n), function () { foto = carpetaFotos + '/' + n; ir('foto') })
            }
            return { texto: fotos.count > 0 ? 'Alertas, de la más nueva a la más vieja' : 'No hay alertas guardadas', opciones: o, volver: a('vigilar') }
        }
        if (pagina === 'foto') {
            return { texto: nombreFecha(foto.substring(foto.lastIndexOf('/') + 1)), opciones: o, volver: a('alertas') }
        }
        if (pagina === 'ayuda') {
            return { texto: 'Para orientarte, sostené el celular derecho a la altura del pecho, con la cámara hacia adelante. Reconoce cosas comunes, como personas, sillas, '
                          + 'mesas y autos. No reconoce escalones, pozos, vidrios ni paredes, y a veces se equivoca. No reemplaza al bastón ni sirve para cruzar la calle. '
                          + 'Para vigilar, dejá el celular enchufado y fijo. Todo se procesa en el celular: las imágenes no salen de acá.',
                     largo: true, opciones: o, volver: a('inicio') }
        }
        if (lista) {
            mas('Orientarme', a('orientar'))
            mas('Vigilar', a('vigilar'))
            mas('Cómo se usa', a('ayuda'))
        }
        return { texto: 'Visión', opciones: o, tVolver: 'Cerrar', volver: function () { Qt.quit() } }
    }
    function leerSiempre(t) { mensaje = t; calladoHasta = Date.now() + 800 + t.length * 65; hablar(t) }
    readonly property var filas: {
        const L = contenido.opciones
        const fin = [{ t: contenido.tVolver || 'Volver', f: contenido.volver }]
        if (L.length + 1 <= 7) return L.concat(fin)
        const total = Math.ceil(L.length / 5)
        const h = hoja % total
        return L.slice(h * 5, h * 5 + 5).concat([{ t: 'Ver más. Página ' + (h + 1) + ' de ' + total, f: function () { hoja = (h + 1) % total; marcada = -1; decirTodo() } }], fin)
    }
    function decirTodo() {
        let t = contenido.texto
        if (pagina === 'orientar' && !avisoDado) {
            t += '. Es una ayuda y puede equivocarse. No reemplaza al bastón ni sirve para cruzar la calle'
            avisoDado = true
        }
        leer(t + '. ' + filas.length + (filas.length === 1 ? ' opción.' : ' opciones.'))
    }
    Timer { id: tDecir; interval: 350; onTriggered: app.decirTodo() }
    function queHay(x, y) {
        if (cabeza.contains(cabeza.mapFromItem(app.contentItem, x, y))) return 0
        for (let i = 0; i < rep.count; i++) {
            const b = rep.itemAt(i)
            if (b && b.contains(b.mapFromItem(app.contentItem, x, y))) return i + 1
        }
        return -1
    }
    function textoArriba() { return mensaje !== '' ? mensaje : contenido.texto }
    function elegir(n) {
        quieto.tocaron()
        if (n === 0) leer(textoArriba())
        else if (filas[n - 1]) { mensaje = ''; filas[n - 1].f() }
    }

    // Exploración con un dedo y doble toque lento: el mismo componente del Main.qml de Runik
    component ToqueNV: MouseArea{
        id: tnv
        property var queHay: function(x, y){ return -1 }
        signal tocado(int n)
        signal elegido(int n)
        property int actual: -1
        property real x0: 0
        property real y0: 0
        property double t0: 0
        property double tAnterior: 0     // hora en que se soltó el primer toque
        property real xAnterior: 0
        property real yAnterior: 0
        property int nAnterior: -1
        property bool segundo: false
        readonly property real lado: Math.min(width, height)
        function distancia(x1, y1, x2, y2){ return Math.abs(x1-x2)+Math.abs(y1-y2) }
        function pasar(x, y){
            let n=queHay(x, y)
            if(n===actual)return
            actual=n
            if(n>=0)tocado(n)
        }
        onPressed: (m) => {
            x0=m.x; y0=m.y; t0=Date.now()
            segundo=t0-tAnterior<=app.msDobleToque
                    && (distancia(m.x, m.y, xAnterior, yAnterior)<lado*0.15 || queHay(m.x, m.y)===nAnterior)
            if(segundo)return
            actual=-1
            pasar(m.x, m.y)
        }
        onPositionChanged: (m) => {
            if(segundo){
                if(distancia(m.x, m.y, x0, y0)<lado*0.08)return
                segundo=false            // se movió: está explorando
            }
            pasar(m.x, m.y)
        }
        onReleased: (m) => {
            let toque=distancia(m.x, m.y, x0, y0)<lado*0.08 && Date.now()-t0<900
            let fueSegundo=segundo
            let n=nAnterior
            segundo=false
            tAnterior=0
            actual=-1
            if(!toque)return
            if(fueSegundo){
                if(n>=0)elegido(n)
                return
            }
            tAnterior=Date.now()
            xAnterior=m.x; yAnterior=m.y
            nAnterior=queHay(m.x, m.y)
        }
        onCanceled: { segundo=false; tAnterior=0; actual=-1 }
    }

    // ---------- Cámara ----------
    // Qt decide cómo decodificar los videos al crear el primer objeto de QtMultimedia, y el plugin tiene que
    // pedirle antes que lo haga con el procesador. Por eso todo esto se crea recién con el plugin cargado.
    readonly property var salida: medios.item ? medios.item.pantalla : null
    readonly property rect donde: salida ? salida.contentRect : Qt.rect(0, 0, 0, 0)
    Component {
        id: componenteMedios
        Item {
            id: medio
            readonly property alias pantalla: imagen
            VideoOutput {
                id: imagen
                anchors.fill: parent
                visible: app.conCamara
                fillMode: VideoOutput.PreserveAspectFit
                Accessible.ignored: true
            }
            MediaDevices { id: equipos }
            readonly property var trasera: {
                const L = equipos.videoInputs
                for (let i = 0; i < L.length; i++) if (L[i].position === CameraDevice.BackFace) return L[i]
                return equipos.defaultVideoInput
            }
            CaptureSession {
                camera: Camera {
                    id: camara
                    cameraDevice: medio.trasera
                    active: app.conCamara && !app.deRed && app.v !== null && app.v.camara === 1 && Qt.application.state === Qt.ApplicationActive
                    torchMode: app.linterna && active ? Camera.TorchOn : Camera.TorchOff
                }
                videoOutput: app.deRed ? null : imagen
            }
            MediaPlayer {
                id: red
                videoOutput: app.deRed ? imagen : null
                source: app.deRed ? cfg.direccion : ''
                onSourceChanged: if (source.toString() !== '') play()
                onErrorOccurred: { app.avisar("No se puede ver la cámara de red. Se vuelve a intentar"); tRed.restart() }
                onMediaStatusChanged: if (mediaStatus === MediaPlayer.EndOfMedia) tRed.restart()
            }
            // Si se corta la cámara de red, se vuelve a intentar sola
            Timer { id: tRed; interval: 8000; onTriggered: if (app.deRed) { red.stop(); app.mensaje = ''; red.play() } }
        }
    }
    FolderListModel {
        id: fotos
        folder: app.carpetaFotos
        nameFilters: ["alerta_*.jpg"]
        showDirs: false
        sortField: FolderListModel.Name
        sortReversed: true
    }

    // ---------- Lo que se ve ----------
    Column {
        id: col
        anchors.fill: parent
        anchors.margins: app.fs * 0.5
        spacing: app.fs * 0.4
        readonly property bool conImagen: app.conCamara || app.pagina === 'foto'
        readonly property real altoImagen: conImagen ? height * (app.pagina === 'foto' ? 0.6 : 0.38) : 0
        readonly property real altoCabeza: height * (app.contenido.largo ? 0.6 : conImagen ? 0.12 : rep.count > 5 ? 0.16 : 0.25)
        Text {
            id: cabeza
            width: parent.width
            height: col.altoCabeza
            text: app.textoArriba()
            textFormat: Text.PlainText
            color: 'white'
            font.pixelSize: app.fs * 1.5
            fontSizeMode: Text.Fit
            minimumPixelSize: 12
            font.bold: true
            wrapMode: Text.WordWrap
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            Accessible.role: Accessible.StaticText
            Accessible.name: text
        }
        Item {
            id: cuadro
            visible: col.conImagen
            width: parent.width
            height: col.altoImagen
            clip: true
            Loader { id: medios; anchors.fill: parent; active: false; sourceComponent: componenteMedios }
            Image {
                anchors.fill: parent
                visible: app.pagina === 'foto'
                source: visible ? app.foto : ''
                fillMode: Image.PreserveAspectFit
                Accessible.ignored: true
            }
            // La zona vigilada
            Rectangle {
                readonly property rect area: app.zonas[cfg.zona].r
                visible: app.pagina === 'vigilar' && cfg.zona > 0
                x: app.donde.x + area.x * app.donde.width
                y: app.donde.y + area.y * app.donde.height
                width: area.width * app.donde.width
                height: area.height * app.donde.height
                color: 'transparent'
                border.color: 'yellow'
                border.width: 3
            }
            Repeater {
                model: app.conCamara && app.v !== null ? app.v.objetos : []
                Rectangle {
                    x: app.donde.x + modelData.x * app.donde.width
                    y: app.donde.y + modelData.y * app.donde.height
                    width: modelData.ancho * app.donde.width
                    height: modelData.alto * app.donde.height
                    color: 'transparent'
                    border.color: 'white'
                    border.width: 4
                    Rectangle {
                        width: rotulo.implicitWidth + app.fs * 0.4
                        height: rotulo.implicitHeight
                        color: 'black'
                        Text {
                            id: rotulo
                            anchors.centerIn: parent
                            text: modelData.nombre
                            color: 'white'
                            font.pixelSize: app.fs * 0.8
                            font.bold: true
                            Accessible.ignored: true
                        }
                    }
                }
            }
        }
        Repeater {
            id: rep
            model: app.filas.length
            Rectangle {
                id: fila
                readonly property string nombre: app.filas[index] ? app.filas[index].t : ''
                readonly property bool esta: app.explorar && app.marcada === index + 1 || zona.pressed
                width: col.width
                height: Math.max(0, (col.height - col.altoCabeza - col.altoImagen - col.spacing * (rep.count + (col.conImagen ? 1 : 0))) / rep.count)
                color: esta ? 'white' : 'black'
                border.color: 'white'
                border.width: 4
                radius: app.fs * 0.3
                Accessible.role: Accessible.Button
                Accessible.name: nombre
                Accessible.focusable: true
                Accessible.onPressAction: app.elegir(index + 1)
                Text {
                    anchors.fill: parent
                    anchors.margins: app.fs * 0.3
                    text: fila.nombre
                    textFormat: Text.PlainText
                    color: fila.esta ? 'black' : 'white'
                    font.pixelSize: app.fs * 1.3
                    fontSizeMode: Text.Fit
                    minimumPixelSize: 12
                    font.bold: true
                    wrapMode: Text.WordWrap
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    Accessible.ignored: true
                }
                MouseArea { id: zona; anchors.fill: parent; enabled: !app.explorar; onClicked: app.elegir(index + 1) }
            }
        }
    }
    ToqueNV {
        anchors.fill: parent
        enabled: app.explorar
        visible: enabled
        queHay: function (x, y) { return app.queHay(x, y) }
        onTocado: (n) => {
            app.marcada = n
            quieto.tocaron()
            app.leer(n === 0 ? app.textoArriba() : app.filas[n - 1].t)
        }
        onElegido: (n) => app.elegir(n)
    }
    // Vigilando con la pantalla a oscuras: el primer toque la vuelve a mostrar
    Rectangle {
        visible: app.oscurecer
        anchors.fill: parent
        color: 'black'
        MouseArea { anchors.fill: parent; onClicked: { quieto.tocaron(); app.leer(app.contenido.texto) } }
        Accessible.role: Accessible.Button
        Accessible.name: 'Vigilando. Mostrar la pantalla'
        Accessible.onPressAction: quieto.tocaron()
    }
}

// Prueba en la PC, sin Qt ni Android. La usa pruebas/probar.sh
//   reconocer modelos lado archivo ancho alto formato giro     (formato: rgb, nv12, nv21, yuv420p)
#include "../src/guia.h"
#include "../src/seguidor.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>

static int fallas = 0;
#define VER(x) do { if (!(x)) { std::printf("FALLA línea %d: %s\n", __LINE__, #x); ++fallas; } } while (0)

static Objeto ob(int clase, float x, float y, float w, float h, int id = 0)
{
    Objeto o;
    o.clase = clase; o.confianza = 0.8f; o.x = x; o.y = y; o.ancho = w; o.alto = h; o.id = id;
    return o;
}

static void sueltas()
{
    VER(Clases::todas().size() == 80 && std::string(Clases::de(79).nombre) == "cepillo de dientes" && std::string(Clases::de(56).nombre) == "silla");
    // Giros: una imagen de 2 x 3 con un punto marcado arriba a la izquierda
    std::vector<uint8_t> px(18, 0);
    px[0] = 255;
    Planos p;
    p.ancho = 2; p.alto = 3; p.p[0] = px.data(); p.salto[0] = 6;
    const struct { int giro, w, h, x, y; } casos[] = {{0, 2, 3, 0, 0}, {90, 3, 2, 2, 0}, {180, 2, 3, 1, 2}, {270, 3, 2, 0, 1}};
    for (const auto &c : casos) {
        p.giro = c.giro; p.espejo = false;
        VER(reducir(p, c.w, c.h).en(c.x, c.y)[2] == 255);
        p.espejo = true;
        VER(reducir(p, c.w, c.h).en(c.w - 1 - c.x, c.y)[2] == 255);
    }
    // Seguidor: mismo número al moverse, un error de un cuadro no aparece, y vuelve si falta un momento
    Seguidor s;
    VER(s.seguir({ob(0, .1f, .2f, .2f, .6f), ob(16, .8f, .8f, .1f, .1f)}, 0).empty());
    auto v = s.seguir({ob(0, .14f, .2f, .2f, .6f)}, 300);
    VER(v.size() == 1 && v[0].clase == 0);
    const int id = v.empty() ? 0 : v[0].id;
    VER(s.seguir({}, 600).empty());
    v = s.seguir({ob(0, .2f, .2f, .2f, .6f)}, 1200);
    VER(v.size() == 1 && v[0].id == id);
    Objeto dudoso = ob(0, .2f, .2f, .2f, .6f);
    dudoso.confianza = 0.3f;
    VER(s.seguir({dudoso}, 1500).size() == 1);      // ya se lo seguía
    s.seguir({}, 3200);
    s.seguir({dudoso}, 3210);
    VER(s.seguir({dudoso}, 3220).empty());          // así no empieza
    VER(Clases::rara(33) && !Clases::rara(32) && !Clases::rara(56) && std::string(Clases::de(18).nombre) == "animal");
    s.seguir({ob(0, .2f, .2f, .2f, .6f)}, 3300);
    v = s.seguir({ob(0, .2f, .2f, .2f, .6f)}, 3600);
    VER(v.size() == 1 && v[0].id != id);

    // Vigilante
    Vigilante g;
    g.clases = {0, 2};
    const auto corre = [&g](int id, int clase, float x, int64_t desde, int64_t hasta) {
        int n = 0;
        for (int64_t t = desde; t <= hasta; t += 300) n += int(g.revisar({ob(clase, x, .3f, .2f, .4f, id)}, t).size());
        return n;
    };
    g.empezar();
    VER(corre(1, 2, .1f, 0, 6000) == 0);          // auto estacionado de antes
    VER(corre(2, 0, .5f, 6300, 6600) == 0);       // pasó un instante
    VER(corre(3, 0, .5f, 7000, 12000) == 1);      // se quedó: una sola alarma
    VER(corre(4, 0, .5f, 13000, 16000) == 0);     // enseguida otra: en pausa
    VER(corre(5, 0, .5f, 40000, 43000) == 1);
    VER(corre(6, 2, .1f, 44000, 47000) == 0);     // el auto estacionado reaparece con otro número
    VER(corre(7, 2, .6f, 48000, 51000) == 1);     // llegó otro auto
    VER(corre(8, 16, .6f, 80000, 83000) == 0);    // un perro, que no se pidió
    g.empezar();
    g.zx = .5f; g.zancho = .5f;
    VER(corre(9, 0, .1f, 0, 5000) == 0 && corre(10, 0, .7f, 6000, 9000) == 1);

    // Solo en movimiento
    Vigilante q;
    q.clases = {0, 2};
    q.soloEnMovimiento = true;
    const auto camina = [&q](int id, int clase, float x, float paso, int veces, int64_t desde) {
        int n = 0;
        for (int i = 0; i < veces; ++i) n += int(q.revisar({ob(clase, x + paso * i, .3f, .2f, .4f, id)}, desde + i * 500).size());
        return n;
    };
    VER(camina(1, 2, .1f, .0f, 20, 0) == 0);             // auto estacionado
    VER(camina(2, 2, .1f, .0f, 20, 30000) == 0);         // reaparece
    VER(camina(2, 2, .1f, .05f, 8, 40000) == 1);         // arranca: avisa una vez
    VER(camina(3, 0, .5f, .0f, 20, 50000) == 0);         // alguien quieto, o un maniquí
    VER(camina(4, 0, .1f, .1f, 2, 70000) == 1);          // pasa rápido: con dos veces alcanza
    VER(camina(5, 16, .1f, .1f, 6, 100000) == 0);        // un perro
    VER(q.revisar({ob(0, .5f, .5f, .05f, .2f, 6)}, 130000).empty());
    VER(q.revisar({ob(0, .49f, .42f, .08f, .32f, 6)}, 130500).size() == 1);   // viene hacia la cámara
    for (int i = 0; i < 40; ++i)                         // el recuadro tiembla
        VER(q.revisar({ob(0, .5f + .01f * float(i % 3), .3f + .01f * float(i % 2), .1f, .3f, 7)}, 200000 + i * 500).empty());

    // Varias áreas: solo cuenta lo que está en alguna
    Vigilante r;
    r.clases = {0};
    r.areas = {{0.f, 0.f, .3f, 1.f}, {.7f, .5f, .3f, .5f}};
    const auto queda = [&r](int id, float x, float y, int64_t desde) {
        int n = 0;
        for (int i = 0; i < 8; ++i) n += int(r.revisar({ob(0, x, y, .1f, .3f, id)}, desde + i * 300).size());
        return n;
    };
    VER(queda(1, .45f, .3f, 0) == 0);                    // en el medio, fuera de las dos
    VER(queda(1, .1f, .3f, 3000) == 1);                  // el mismo entra a la primera: ahora sí, y sin esperar la pausa
    VER(queda(2, .8f, .6f, 40000) == 1);                 // la segunda
    VER(queda(3, .8f, .0f, 80000) == 0);                 // arriba de la segunda

    // Movimiento: quieto, cambio de luz, y algo que se mueve
    Movimiento m;
    Imagen a; a.ancho = a.alto = 64; a.d.assign(64 * 64 * 3, 90);
    Imagen luz = a; luz.d.assign(luz.d.size(), 130);
    Imagen algo = luz;
    for (int y = 10; y < 40; ++y) for (int x = 10; x < 30; ++x) algo.en(x, y)[1] = 20;
    VER(m.medir(a) == 0 && m.medir(a) == 0 && m.medir(luz) == 0 && m.medir(algo) > 0.1 && m.medir(algo) == 0);

    // Palabras
    using namespace Guia;
    VER(describir({}, true) == "No reconozco nada. Puede haber algo que no conozco.");
    VER(describir({ob(0, .4f, .05f, .3f, .9f), ob(56, .0f, .5f, .2f, .25f), ob(56, .1f, .5f, .2f, .22f), ob(2, .75f, .4f, .2f, .1f)}, true)
        == "Adelante: persona, muy cerca. A la izquierda: 2 sillas, cerca. A la derecha: auto.");
    Narrador n;
    n.empezar();
    VER(n.novedades({ob(0, .4f, .3f, .1f, .2f, 1)}, 0, true) == "Persona adelante");
    VER(n.novedades({ob(0, .4f, .3f, .1f, .2f, 1)}, 3000, true).empty());
    VER(n.novedades({ob(0, .4f, .3f, .1f, .22f, 2)}, 5000, true).empty());                    // el mismo con otro número
    VER(n.novedades({ob(0, .3f, .0f, .4f, .95f, 2), ob(56, .0f, .6f, .2f, .2f, 3)}, 9000, true) == "Persona adelante, muy cerca");
    VER(n.novedades({ob(0, .3f, .0f, .4f, .95f, 2), ob(56, .0f, .6f, .2f, .25f, 3)}, 10000, true).empty());  // muy seguido
    VER(n.novedades({ob(0, .3f, .0f, .4f, .95f, 2), ob(56, .0f, .6f, .2f, .25f, 3)}, 12000, true) == "Silla a la izquierda, cerca");
    VER(n.novedades({ob(41, .0f, .6f, .02f, .02f, 9)}, 20000, true).empty());                 // una taza a lo lejos
    Buscador b;
    b.empezar(56);
    VER(b.guiar({ob(0, .4f, .3f, .1f, .2f)}, 0, true).empty() && !b.centrado());
    VER(b.guiar({ob(56, .8f, .5f, .1f, .1f)}, 100, true) == "Silla a la derecha");
    VER(b.guiar({ob(56, .8f, .5f, .1f, .1f)}, 1500, true).empty());
    VER(b.guiar({ob(56, .4f, .5f, .2f, .3f)}, 1800, true) == "Silla adelante, cerca" && b.centrado());
    VER(b.guiar({}, 2500, true).empty() && b.guiar({}, 3500, true).find("Ya no veo: silla") == 0 && b.guiar({}, 6000, true).empty());
}

int main(int c, char **a)
{
    if (c < 8) {
        sueltas();
        std::printf(fallas ? "%d fallas\n" : "Pruebas sueltas: todo bien\n", fallas);
        return fallas != 0;
    }
    std::ifstream f(a[3], std::ios::binary);
    const std::vector<uint8_t> d(std::istreambuf_iterator<char>(f), {});
    Planos p;
    p.ancho = std::atoi(a[4]); p.alto = std::atoi(a[5]); p.giro = std::atoi(a[7]);
    p.p[0] = d.data(); p.salto[0] = p.ancho;
    p.p[1] = d.data() + p.ancho * p.alto;
    if (!std::strcmp(a[6], "rgb")) { p.formato = Planos::Rgb; p.salto[0] = p.ancho * 3; }
    else if (!std::strcmp(a[6], "yuv420p")) { p.formato = Planos::Yuv420p; p.salto[1] = p.salto[2] = p.ancho / 2; p.p[2] = p.p[1] + p.ancho * p.alto / 4; }
    else { p.formato = !std::strcmp(a[6], "nv12") ? Planos::Nv12 : Planos::Nv21; p.salto[1] = p.ancho; }
    const int lado = std::atoi(a[2]);
    const std::string base = std::string(a[1]) + (lado == 416 ? "/nanodet-ELite1_416" : "/nanodet-ELite2_512");
    Detector det;
    const std::string e = det.cargar(base + ".param", base + ".bin", lado, 2);
    if (!e.empty()) { std::printf("%s\n", e.c_str()); return 1; }
    det.buscar(p, 0.4f);
    const auto t0 = std::chrono::steady_clock::now();
    const std::vector<Objeto> r = det.buscar(p, 0.4f);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    for (const Objeto &o : r)
        std::printf("  %-12s %2.0f %%  x %.2f y %.2f  %.2f x %.2f\n", Clases::de(o.clase).nombre, o.confianza * 100, o.x, o.y, o.ancho, o.alto);
    std::printf("  (%.0f ms) %s\n", ms, Guia::describir(r, anchoDerecho(p) < altoDerecho(p)).c_str());
    return r.empty();
}

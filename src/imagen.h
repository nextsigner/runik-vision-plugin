#ifndef VISION_IMAGEN_H
#define VISION_IMAGEN_H

#include <algorithm>
#include <cstdint>
#include <vector>

// Pasa un cuadro de la cámara a una imagen chica, derecha y en color. No usa Qt, Android ni ncnn,
// así se puede probar en la PC: ver pruebas/

struct Planos
{
    enum Formato { Yuv420p, Nv12, Nv21, Rgba, Bgra, Rgb };
    Formato formato = Rgb;
    int ancho = 0, alto = 0;
    const uint8_t *p[3] = {nullptr, nullptr, nullptr};
    int salto[3] = {0, 0, 0};   // bytes por renglón
    int giro = 0;               // grados, en el sentido del reloj, para verla derecha
    bool espejo = false;        // después de girar
};

struct Imagen                   // 3 bytes por punto: azul, verde, rojo
{
    int ancho = 0, alto = 0;
    std::vector<uint8_t> d;
    uint8_t *en(int x, int y) { return &d[size_t((y * ancho + x) * 3)]; }
    const uint8_t *en(int x, int y) const { return &d[size_t((y * ancho + x) * 3)]; }
};

// Medidas ya derecha
inline int anchoDerecho(const Planos &o) { return o.giro % 180 ? o.alto : o.ancho; }
inline int altoDerecho(const Planos &o) { return o.giro % 180 ? o.ancho : o.alto; }

inline uint8_t acotar(int v) { return uint8_t(v < 0 ? 0 : v > 255 ? 255 : v); }

inline void punto(const Planos &o, int x, int y, int *bgr)
{
    const uint8_t *r = o.p[0] + y * o.salto[0];
    switch (o.formato) {
    case Planos::Rgba: r += x * 4; bgr[0] += r[2]; bgr[1] += r[1]; bgr[2] += r[0]; return;
    case Planos::Bgra: r += x * 4; bgr[0] += r[0]; bgr[1] += r[1]; bgr[2] += r[2]; return;
    case Planos::Rgb:  r += x * 3; bgr[0] += r[2]; bgr[1] += r[1]; bgr[2] += r[0]; return;
    default: break;
    }
    int u, v;
    const int cx = x / 2, cy = y / 2;
    if (o.formato == Planos::Yuv420p) {
        u = o.p[1][cy * o.salto[1] + cx];
        v = o.p[2][cy * o.salto[2] + cx];
    } else {
        const uint8_t *c = o.p[1] + cy * o.salto[1] + cx * 2;
        u = c[o.formato == Planos::Nv21];
        v = c[o.formato == Planos::Nv12];
    }
    const int l = (r[x] - 16) * 1192;
    u -= 128;
    v -= 128;
    bgr[0] += acotar((l + 2066 * u) >> 10);
    bgr[1] += acotar((l - 833 * v - 400 * u) >> 10);
    bgr[2] += acotar((l + 1634 * v) >> 10);
}

// Reduce a ese tamaño promediando hasta 3 x 3 puntos, para no perder objetos finos
inline Imagen reducir(const Planos &o, int ancho, int alto)
{
    Imagen s;
    s.ancho = ancho;
    s.alto = alto;
    s.d.resize(size_t(ancho * alto * 3));
    const int dw = anchoDerecho(o), dh = altoDerecho(o);
    const int n = std::clamp(std::min(dw / ancho, dh / alto), 1, 3);
    for (int y = 0; y < alto; ++y) {
        for (int x = 0; x < ancho; ++x) {
            int c[3] = {0, 0, 0};
            for (int j = 0; j < n; ++j) {
                for (int i = 0; i < n; ++i) {
                    int px = int((int64_t(x * n + i) * 2 + 1) * dw / (2 * ancho * n));
                    const int py = int((int64_t(y * n + j) * 2 + 1) * dh / (2 * alto * n));
                    if (o.espejo)
                        px = dw - 1 - px;
                    switch (o.giro) {   // del punto derecho al punto original
                    case 90:  punto(o, py, o.alto - 1 - px, c); break;
                    case 180: punto(o, o.ancho - 1 - px, o.alto - 1 - py, c); break;
                    case 270: punto(o, o.ancho - 1 - py, px, c); break;
                    default:  punto(o, px, py, c);
                    }
                }
            }
            uint8_t *d = s.en(x, y);
            for (int k = 0; k < 3; ++k)
                d[k] = uint8_t(c[k] / (n * n));
        }
    }
    return s;
}

// Cuánto cambió la imagen desde la anterior, de 0 a 1: parte de los cuadraditos con un cambio claro.
// Se descuenta el cambio general de luz (una nube, una lámpara).
class Movimiento
{
public:
    double medir(const Imagen &img)
    {
        constexpr int N = 32;
        std::vector<int> ahora(N * N);
        long total = 0;
        for (int y = 0; y < N; ++y) {
            for (int x = 0; x < N; ++x) {
                const int x0 = x * img.ancho / N, x1 = std::max(x0 + 1, (x + 1) * img.ancho / N);
                const int y0 = y * img.alto / N, y1 = std::max(y0 + 1, (y + 1) * img.alto / N);
                long s = 0;
                for (int j = y0; j < y1; ++j)
                    for (int i = x0; i < x1; ++i)
                        s += img.en(i, j)[1];
                ahora[size_t(y * N + x)] = int(s / ((x1 - x0) * (y1 - y0)));
                total += ahora[size_t(y * N + x)];
            }
        }
        const int luz = int(total / (N * N));
        int cambiaron = 0;
        if (!m_antes.empty()) {
            for (size_t i = 0; i < ahora.size(); ++i)
                cambiaron += std::abs((ahora[i] - luz) - (m_antes[i] - m_luz)) > 12;
        }
        m_antes.swap(ahora);
        m_luz = luz;
        return double(cambiaron) / (N * N);
    }
    int luz() const { return m_luz; }   // promedio de la última imagen, de 0 a 255
    void olvidar() { m_antes.clear(); }

private:
    std::vector<int> m_antes;
    int m_luz = 0;
};

#endif // VISION_IMAGEN_H

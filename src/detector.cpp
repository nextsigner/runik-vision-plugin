#include "detector.h"

#include <ncnn/net.h>

#include <algorithm>
#include <cmath>

Detector::Detector() = default;
Detector::~Detector() = default;

std::string Detector::cargar(const std::string &param, const std::string &bin, int lado, int hilos)
{
    auto red = std::make_unique<ncnn::Net>();
    red->opt.num_threads = hilos;
    red->opt.use_vulkan_compute = false;
    if (red->load_param(param.c_str()) != 0)
        return "No se pudo leer " + param;
    if (red->load_model(bin.c_str()) != 0)
        return "No se pudo leer " + bin;
    m_red = std::move(red);
    m_lado = lado;
    return std::string();
}

static float superposicion(const Objeto &a, const Objeto &b)
{
    const float w = std::min(a.x + a.ancho, b.x + b.ancho) - std::max(a.x, b.x);
    const float h = std::min(a.y + a.alto, b.y + b.alto) - std::max(a.y, b.y);
    if (w <= 0 || h <= 0)
        return 0;
    return w * h / (a.ancho * a.alto + b.ancho * b.alto - w * h);
}

std::vector<Objeto> Detector::buscar(const Planos &cuadro, float confianza, Imagen *chica)
{
    std::vector<Objeto> todos, r;
    const int W = anchoDerecho(cuadro), H = altoDerecho(cuadro);
    if (!m_red || W < 8 || H < 8)
        return r;
    const int w = W >= H ? m_lado : std::max(1, m_lado * W / H);
    const int h = W >= H ? std::max(1, m_lado * H / W) : m_lado;
    Imagen img = reducir(cuadro, w, h);

    // La red trabaja con medidas múltiplos de 32: se completa con bordes
    const ncnn::Mat entra = ncnn::Mat::from_pixels(img.d.data(), ncnn::Mat::PIXEL_BGR, w, h);
    const int bw = (w + 31) / 32 * 32 - w, bh = (h + 31) / 32 * 32 - h;
    ncnn::Mat completa;
    ncnn::copy_make_border(entra, completa, bh / 2, bh - bh / 2, bw / 2, bw - bw / 2, ncnn::BORDER_CONSTANT, 0.f);
    const float media[3] = {127.f, 127.f, 127.f}, escala[3] = {1 / 128.f, 1 / 128.f, 1 / 128.f};
    completa.substract_mean_normalize(media, escala);

    ncnn::Extractor ex = m_red->create_extractor();
    ex.input("input.1", completa);
    for (const int paso : {8, 16, 32}) {
        ncnn::Mat clases, bordes;
        if (ex.extract(("cls_pred_stride_" + std::to_string(paso)).c_str(), clases) != 0
            || ex.extract(("dis_pred_stride_" + std::to_string(paso)).c_str(), bordes) != 0)
            return r;
        const int columnas = completa.w / paso;
        const int n = bordes.w / 4;
        for (int i = 0; i < clases.h; ++i) {
            const float *c = clases.row(i);
            const int mejor = int(std::max_element(c, c + clases.w) - c);
            if (c[mejor] < confianza)
                continue;
            // La distancia a cada borde viene como una distribución: se toma su promedio
            float lados[4];
            for (int k = 0; k < 4; ++k) {
                const float *b = bordes.row(i) + k * n;
                const float tope = *std::max_element(b, b + n);
                float suma = 0, total = 0;
                for (int l = 0; l < n; ++l) {
                    const float e = std::exp(b[l] - tope);
                    total += e;
                    suma += e * float(l);
                }
                lados[k] = suma / total * float(paso);
            }
            const float cx = (float(i % columnas) + 0.5f) * float(paso) - float(bw / 2);
            const float cy = (float(i / columnas) + 0.5f) * float(paso) - float(bh / 2);
            const float x0 = std::clamp((cx - lados[0]) / float(w), 0.f, 1.f), x1 = std::clamp((cx + lados[2]) / float(w), 0.f, 1.f);
            const float y0 = std::clamp((cy - lados[1]) / float(h), 0.f, 1.f), y1 = std::clamp((cy + lados[3]) / float(h), 0.f, 1.f);
            if (x1 - x0 < 0.005f || y1 - y0 < 0.005f)
                continue;
            Objeto o;
            o.clase = mejor;
            o.confianza = c[mejor];
            o.x = x0;
            o.y = y0;
            o.ancho = x1 - x0;
            o.alto = y1 - y0;
            todos.push_back(o);
        }
    }
    // De los que marcan lo mismo queda el más seguro
    std::sort(todos.begin(), todos.end(), [](const Objeto &a, const Objeto &b) { return a.confianza > b.confianza; });
    for (const Objeto &o : todos) {
        const bool repetido = std::any_of(r.begin(), r.end(), [&o](const Objeto &q) {
            return superposicion(o, q) > (o.clase == q.clase ? 0.5f : 0.75f);
        });
        if (!repetido)
            r.push_back(o);
    }
    if (chica)
        *chica = std::move(img);
    return r;
}

#ifndef VISION_DETECTOR_H
#define VISION_DETECTOR_H

#include "imagen.h"

#include <memory>
#include <string>
#include <vector>

// Un objeto encontrado. Las medidas van de 0 a 1 sobre la imagen derecha.
struct Objeto
{
    int clase = 0;
    float confianza = 0;
    float x = 0, y = 0, ancho = 0, alto = 0;
    int id = 0;          // el mismo mientras se lo siga viendo (lo pone Seguidor)
};

namespace ncnn { class Net; }

// Reconoce objetos con NanoDet y ncnn. No usa Qt ni Android.
class Detector
{
public:
    Detector();
    ~Detector();
    // Devuelve el error, o vacío. lado: 416 o 512, según el modelo.
    std::string cargar(const std::string &param, const std::string &bin, int lado, int hilos);
    std::vector<Objeto> buscar(const Planos &cuadro, float confianza, Imagen *chica = nullptr);

private:
    std::unique_ptr<ncnn::Net> m_red;
    int m_lado = 416;
};

#endif // VISION_DETECTOR_H

#ifndef VISION_GUIA_H
#define VISION_GUIA_H

#include "clases.h"
#include "detector.h"

#include <algorithm>
#include <map>

// Pone en palabras lo que se ve, para orientar a una persona no vidente. No usa Qt ni Android.

namespace Guia {

enum Lado { Izquierda, Adelante, Derecha };
enum Cerca { MuyCerca, Cerca_, Lejos };

inline Lado lado(const Objeto &o)
{
    const float c = o.x + o.ancho / 2;
    // Algo grande que cruza el medio está adelante aunque su centro esté corrido
    if (o.x < 0.4f && o.x + o.ancho > 0.6f)
        return Adelante;
    return c < 0.36f ? Izquierda : c > 0.64f ? Derecha : Adelante;
}

// Metros, muy aproximados: por el tamaño habitual de cada objeto y una cámara de celular común.
// Solo se usa para decir "cerca" o "muy cerca", nunca se dice el número.
inline float metros(const Objeto &o, bool vertical)
{
    const float foco = vertical ? 0.78f : 1.25f;
    return Clases::de(o.clase).altura * foco / std::max(0.01f, o.alto);
}

inline Cerca cercania(const Objeto &o, bool vertical)
{
    const float m = metros(o, vertical);
    return m < 1.5f || o.ancho * o.alto > 0.55f ? MuyCerca : m < 3.5f ? Cerca_ : Lejos;
}

inline std::string cantidad(int clase, int n)
{
    const Clases::Clase &c = Clases::de(clase);
    return n == 1 ? c.nombre : std::to_string(n) + " " + c.plural;
}

inline const char *texto(Lado l) { return l == Izquierda ? "a la izquierda" : l == Derecha ? "a la derecha" : "adelante"; }
inline const char *texto(Cerca c) { return c == MuyCerca ? "muy cerca" : c == Cerca_ ? "cerca" : ""; }

inline std::string mayuscula(std::string s)
{
    if (!s.empty() && s[0] >= 'a' && s[0] <= 'z')
        s[0] = char(s[0] - 32);
    return s;
}

// Todo lo que hay: "Adelante: persona, muy cerca; 2 sillas. A la derecha: auto."
inline std::string describir(const std::vector<Objeto> &vistos, bool vertical)
{
    if (vistos.empty())
        return "No reconozco nada. Puede haber algo que no conozco.";
    std::string r;
    for (const Lado l : {Adelante, Izquierda, Derecha}) {
        std::map<int, std::pair<int, Cerca>> grupos;   // clase -> cuántos y el más cercano
        for (const Objeto &o : vistos) {
            if (lado(o) != l)
                continue;
            const Cerca c = cercania(o, vertical);
            auto g = grupos.emplace(o.clase, std::make_pair(0, c)).first;
            ++g->second.first;
            g->second.second = std::min(g->second.second, c);
        }
        if (grupos.empty())
            continue;
        std::vector<std::pair<int, std::pair<int, Cerca>>> orden(grupos.begin(), grupos.end());
        std::stable_sort(orden.begin(), orden.end(), [](const auto &a, const auto &b) { return a.second.second < b.second.second; });
        if (orden.size() > 4)
            orden.resize(4);
        r += (r.empty() ? "" : " ") + mayuscula(texto(l)) + ": ";
        for (size_t i = 0; i < orden.size(); ++i) {
            const std::string c = texto(orden[i].second.second);
            r += (i ? "; " : "") + cantidad(orden[i].first, orden[i].second.first) + (c.empty() ? "" : ", " + c);
        }
        r += ".";
    }
    return r;
}

// Habla solo, pero poco: lo nuevo, lo que se acerca y lo que cambia de lado
class Narrador
{
public:
    void empezar()
    {
        m_dicho.clear();
        m_clases.clear();
        m_ultimo = -100000;
    }

    // Qué decir ahora, o vacío
    std::string novedades(const std::vector<Objeto> &vistos, int64_t ahora, bool vertical)
    {
        const Objeto *mejor = nullptr;
        int puntos = 0;
        for (const Objeto &o : vistos) {
            const Lado l = lado(o);
            const Cerca c = cercania(o, vertical);
            const auto d = m_dicho.find(o.id);
            const auto k = m_clases.find({o.clase, l});
            int p = 0;
            const bool peligro = l == Adelante && c == MuyCerca;
            if (d == m_dicho.end())
                p = k != m_clases.end() && ahora - k->second < 8000 ? 0 : 2;       // nuevo, si no se dijo uno igual recién
            else if (peligro && d->second.cerca != MuyCerca)
                p = 3;                                                             // se vino encima
            else if (l != d->second.lado && ahora - d->second.cuando > 5000)
                p = 1;
            if (p && peligro)
                p = 4;
            const Clases::Grupo g = Clases::de(o.clase).grupo;
            if (p && p < 4 && c == Lejos && g != Clases::Persona && g != Clases::Vehiculo && g != Clases::Via)
                p = 0;                                                             // una taza a lo lejos no interesa
            if (p > puntos || (p && p == puntos && o.ancho * o.alto > mejor->ancho * mejor->alto)) {
                puntos = p;
                mejor = &o;
            }
        }
        // Lo urgente interrumpe antes que lo demás
        if (!mejor || ahora - m_ultimo < (puntos >= 3 ? 1200 : 2500))
            return std::string();
        const Lado l = lado(*mejor);
        const Cerca c = cercania(*mejor, vertical);
        int cuantos = 0;
        for (const Objeto &o : vistos) {
            if (o.clase == mejor->clase && lado(o) == l) {
                ++cuantos;
                m_dicho[o.id] = {l, cercania(o, vertical), ahora};
            }
        }
        m_clases[{mejor->clase, l}] = ahora;
        m_ultimo = ahora;
        if (m_dicho.size() > 1000)
            m_dicho.erase(m_dicho.begin(), std::next(m_dicho.begin(), 500));
        const std::string t = texto(c);
        return mayuscula(cantidad(mejor->clase, cuantos)) + " " + texto(l) + (t.empty() ? "" : ", " + t);
    }

private:
    struct Dicho { Lado lado; Cerca cerca; int64_t cuando; };
    std::map<int, Dicho> m_dicho;
    std::map<std::pair<int, int>, int64_t> m_clases;
    int64_t m_ultimo = -100000;
};

// Guía hacia un objeto: "Silla a la derecha", "Silla adelante, cerca"
class Buscador
{
public:
    void empezar(int clase)
    {
        m_clase = clase;
        m_texto.clear();
        m_visto = m_hablo = -1;
        m_tiene = false;
    }
    int clase() const { return m_clase; }
    bool centrado() const { return m_tiene && m_lado == Adelante; }

    std::string guiar(const std::vector<Objeto> &vistos, int64_t ahora, bool vertical)
    {
        const Objeto *o = nullptr;   // el más grande: suele ser el más cercano
        for (const Objeto &v : vistos) {
            if (v.clase == m_clase && (!o || v.alto > o->alto))
                o = &v;
        }
        if (!o) {
            if (m_tiene && ahora - m_visto > 1500) {
                m_tiene = false;
                m_texto.clear();
                m_hablo = ahora;
                return "Ya no veo: " + std::string(Clases::de(m_clase).nombre) + ". Volvé despacio hacia donde estaba";
            }
            return std::string();
        }
        m_visto = ahora;
        m_tiene = true;
        m_lado = lado(*o);
        const std::string c = texto(cercania(*o, vertical));
        const std::string t = mayuscula(Clases::de(m_clase).nombre) + " " + texto(m_lado) + (c.empty() ? "" : ", " + c);
        if (t == m_texto ? ahora - m_hablo < 4000 : ahora - m_hablo < 900 && m_hablo >= 0)
            return std::string();
        m_texto = t;
        m_hablo = ahora;
        return t;
    }

private:
    int m_clase = -1;
    Lado m_lado = Adelante;
    std::string m_texto;
    int64_t m_visto = -1, m_hablo = -1;
    bool m_tiene = false;
};

} // namespace Guia

#endif // VISION_GUIA_H

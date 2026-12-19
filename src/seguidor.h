#ifndef VISION_SEGUIDOR_H
#define VISION_SEGUIDOR_H

#include "clases.h"
#include "detector.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>

// Le da un número a cada objeto y lo mantiene mientras se lo ve, aunque falte en algún cuadro.
// Así no se avisa dos veces por lo mismo ni por un error de un solo cuadro. No usa Qt ni Android.
class Seguidor
{
public:
    static constexpr int64_t kMemoria = 1500;   // ms que se espera a que reaparezca
    static constexpr float kMargen = 0.12f;     // a lo que ya se sigue se le pide menos certeza
    float umbral = 0.4f;                        // certeza para empezar a seguir algo

    std::vector<Objeto> seguir(const std::vector<Objeto> &vistos, int64_t ahora)
    {
        std::vector<bool> usado(vistos.size(), false);
        for (Pista &p : m_pistas) {
            int mejor = -1;
            float puntaje = 0.2f;
            for (size_t i = 0; i < vistos.size(); ++i) {
                if (usado[i] || vistos[i].clase != p.o.clase)
                    continue;
                const float s = parecido(p.o, vistos[i]);
                if (s > puntaje) {
                    puntaje = s;
                    mejor = int(i);
                }
            }
            if (mejor < 0)
                continue;
            const Objeto &n = vistos[size_t(mejor)];
            usado[size_t(mejor)] = true;
            // Suaviza el recuadro, para que no tiemble
            const float k = 0.65f;
            p.o.x += (n.x - p.o.x) * k;
            p.o.y += (n.y - p.o.y) * k;
            p.o.ancho += (n.ancho - p.o.ancho) * k;
            p.o.alto += (n.alto - p.o.alto) * k;
            p.o.confianza = n.confianza;
            ++p.veces;
            p.ultimo = ahora;
        }
        m_pistas.erase(std::remove_if(m_pistas.begin(), m_pistas.end(), [ahora](const Pista &p) {
                           return ahora - p.ultimo > (p.veces > 1 ? kMemoria : 700);
                       }), m_pistas.end());
        for (size_t i = 0; i < vistos.size(); ++i) {
            if (usado[i] || vistos[i].confianza < umbral)
                continue;
            Pista p;
            p.o = vistos[i];
            p.o.id = ++m_id;
            p.ultimo = ahora;
            m_pistas.push_back(p);
        }
        std::vector<Objeto> r;
        for (const Pista &p : m_pistas) {
            if (p.veces > 1 && p.ultimo == ahora)
                r.push_back(p.o);
        }
        return r;
    }
    void olvidar() { m_pistas.clear(); }

    static float parecido(const Objeto &a, const Objeto &b)
    {
        const float w = std::min(a.x + a.ancho, b.x + b.ancho) - std::max(a.x, b.x);
        const float h = std::min(a.y + a.alto, b.y + b.alto) - std::max(a.y, b.y);
        if (w > 0 && h > 0) {
            const float i = w * h;
            return std::max(0.21f, i / (a.ancho * a.alto + b.ancho * b.alto - i));
        }
        // Sin superponerse: solo si quedó al lado y es del mismo tamaño (se movió rápido)
        const float dx = std::abs(a.x + a.ancho / 2 - b.x - b.ancho / 2), dy = std::abs(a.y + a.alto / 2 - b.y - b.alto / 2);
        const float t = std::min(a.alto, b.alto) / std::max(a.alto, b.alto);
        return dx < (a.ancho + b.ancho) * 0.75f && dy < a.alto * 0.4f && t > 0.7f ? 0.205f : 0.f;
    }

private:
    struct Pista
    {
        Objeto o;
        int veces = 1;
        int64_t ultimo = 0;
    };
    std::vector<Pista> m_pistas;
    int m_id = 0;
};

struct Area { float x, y, ancho, alto; };   // de 0 a 1

// Decide cuándo algo merece una alarma
class Vigilante
{
public:
    std::set<int> clases;                         // vacío: todas
    float zx = 0, zy = 0, zancho = 1, zalto = 1;  // zona vigilada, de 0 a 1
    std::vector<Area> areas;                      // vacío: cualquier lugar. Si no, tiene que estar en alguna
    int64_t persistencia = 1000;                  // ms que tiene que quedarse
    int64_t pausa = 20000;                        // ms entre alarmas de la misma clase
    bool soloEnMovimiento = false;                // solo lo que cambió de lugar: no un auto estacionado ni alguien quieto

    void empezar()
    {
        m_desde.clear();
        m_ultima.clear();
        m_conocidos.clear();
        m_inicio = -1;
    }

    // Los que disparan una alarma ahora
    std::vector<Objeto> revisar(const std::vector<Objeto> &vistos, int64_t ahora)
    {
        if (m_inicio < 0)
            m_inicio = ahora;
        std::vector<Objeto> r;
        for (const Objeto &o : vistos) {
            if (!clases.empty() && !clases.count(o.clase))
                continue;
            // Cuenta dónde apoya, no el centro: una persona alta puede tapar una zona que está detrás
            const float px = o.x + o.ancho / 2, py = o.y + o.alto * 0.9f;
            if (px < zx || px > zx + zancho || py < zy || py > zy + zalto)
                continue;
            if (!areas.empty() && std::none_of(areas.begin(), areas.end(), [&o](const Area &a) { return estaEn(a, o); }))
                continue;
            auto &d = m_desde[o.id];
            if (d.avisado)
                continue;
            if (!d.veces++)
                d.cuando = ahora;
            if (d.veces == 1)
                d.donde = o;
            if (soloEnMovimiento ? !seMovio(d.donde, o) : d.veces < 3 || ahora - d.cuando < persistencia)
                continue;
            d.avisado = true;
            // Lo que ya estaba quieto al empezar (un auto estacionado, una silla) no es novedad,
            // tampoco si se lo pierde de vista y reaparece. Con personas y animales sí se avisa.
            const Clases::Grupo g = Clases::de(o.clase).grupo;
            if (!soloEnMovimiento && g != Clases::Persona && g != Clases::Animal) {
                const bool estaba = std::any_of(m_conocidos.begin(), m_conocidos.end(), [&o](const Objeto &c) {
                    return c.clase == o.clase && Seguidor::parecido(c, o) > 0.5f;
                });
                if (!estaba)
                    m_conocidos.push_back(o);
                if (estaba || d.cuando - m_inicio < 3000)
                    continue;
            }
            const auto u = m_ultima.find(o.clase);
            if (u != m_ultima.end() && ahora - u->second < pausa)
                continue;
            m_ultima[o.clase] = ahora;
            r.push_back(o);
        }
        if (m_desde.size() > 2000)   // días funcionando
            m_desde.erase(m_desde.begin(), std::next(m_desde.begin(), 1000));
        return r;
    }

    // Apoya en el área, o tiene adentro la mitad de su recuadro
    static bool estaEn(const Area &a, const Objeto &o)
    {
        const float px = o.x + o.ancho / 2, py = o.y + o.alto * 0.9f;
        if (px >= a.x && px <= a.x + a.ancho && py >= a.y && py <= a.y + a.alto)
            return true;
        const float w = std::min(a.x + a.ancho, o.x + o.ancho) - std::max(a.x, o.x);
        const float h = std::min(a.y + a.alto, o.y + o.alto) - std::max(a.y, o.y);
        return w > 0 && h > 0 && w * h >= 0.5f * o.ancho * o.alto;
    }

    // Comparado con su propio tamaño: el recuadro de algo quieto tiembla un poco. Acercarse también es moverse.
    static bool seMovio(const Objeto &a, const Objeto &b)
    {
        const float dx = std::abs(a.x + a.ancho / 2 - b.x - b.ancho / 2) / std::max(0.01f, std::max(a.ancho, b.ancho));
        const float dy = std::abs(a.y + a.alto - b.y - b.alto) / std::max(0.01f, std::max(a.alto, b.alto));
        const float crece = std::max(a.alto, b.alto) / std::max(0.01f, std::min(a.alto, b.alto));
        return dx > 0.3f || dy > 0.2f || crece > 1.3f;
    }

private:
    struct Dato
    {
        Objeto donde;             // la primera vez que se lo vio
        int64_t cuando = 0;
        int veces = 0;
        bool avisado = false;
    };
    std::map<int, Dato> m_desde;
    std::map<int, int64_t> m_ultima;
    std::vector<Objeto> m_conocidos;
    int64_t m_inicio = -1;
};

#endif // VISION_SEGUIDOR_H

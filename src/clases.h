#ifndef VISION_CLASES_H
#define VISION_CLASES_H

#include <string>
#include <vector>

// Los 80 objetos que conoce el modelo (COCO), en el orden del modelo.
// A caballos, vacas, ovejas y otros se los llama "animal": el modelo los confunde entre sí y con perros grandes.

namespace Clases {

enum Grupo { Persona, Vehiculo, Animal, Via, Mueble, Cosa };

struct Clase
{
    const char *nombre;
    const char *plural;
    Grupo grupo;
    float altura;      // metros, aproximada: para estimar si está cerca
};

inline const std::vector<Clase> &todas()
{
    static const std::vector<Clase> c = {
        {"persona", "personas", Persona, 1.65f}, {"bicicleta", "bicicletas", Vehiculo, 1.05f},
        {"auto", "autos", Vehiculo, 1.5f}, {"moto", "motos", Vehiculo, 1.15f},
        {"avión", "aviones", Vehiculo, 10.f}, {"colectivo", "colectivos", Vehiculo, 3.1f},
        {"tren", "trenes", Vehiculo, 3.8f}, {"camión", "camiones", Vehiculo, 3.f},
        {"barco", "barcos", Vehiculo, 3.f}, {"semáforo", "semáforos", Via, 0.9f},
        {"boca de incendio", "bocas de incendio", Via, 0.8f}, {"cartel de pare", "carteles de pare", Via, 0.75f},
        {"parquímetro", "parquímetros", Via, 1.3f}, {"banco", "bancos", Mueble, 0.85f},
        {"pájaro", "pájaros", Animal, 0.2f}, {"gato", "gatos", Animal, 0.3f},
        {"perro", "perros", Animal, 0.55f}, {"animal", "animales", Animal, 1.7f},
        {"animal", "animales", Animal, 0.9f}, {"animal", "animales", Animal, 1.45f},
        {"animal", "animales", Animal, 3.f}, {"animal", "animales", Animal, 1.3f},
        {"animal", "animales", Animal, 1.4f}, {"animal", "animales", Animal, 4.5f},
        {"mochila", "mochilas", Cosa, 0.45f}, {"paraguas", "paraguas", Cosa, 0.7f},
        {"cartera", "carteras", Cosa, 0.3f}, {"corbata", "corbatas", Cosa, 0.45f},
        {"valija", "valijas", Cosa, 0.65f}, {"frisbee", "frisbees", Cosa, 0.2f},
        {"esquís", "esquís", Cosa, 1.5f}, {"tabla de nieve", "tablas de nieve", Cosa, 1.4f},
        {"pelota", "pelotas", Cosa, 0.22f}, {"barrilete", "barriletes", Cosa, 0.8f},
        {"bate", "bates", Cosa, 0.8f}, {"guante de béisbol", "guantes de béisbol", Cosa, 0.25f},
        {"patineta", "patinetas", Cosa, 0.15f}, {"tabla de surf", "tablas de surf", Cosa, 1.8f},
        {"raqueta", "raquetas", Cosa, 0.68f}, {"botella", "botellas", Cosa, 0.27f},
        {"copa", "copas", Cosa, 0.2f}, {"taza o vaso", "tazas o vasos", Cosa, 0.11f},
        {"tenedor", "tenedores", Cosa, 0.18f}, {"cuchillo", "cuchillos", Cosa, 0.2f},
        {"cuchara", "cucharas", Cosa, 0.17f}, {"bol", "boles", Cosa, 0.1f},
        {"banana", "bananas", Cosa, 0.15f}, {"manzana", "manzanas", Cosa, 0.08f},
        {"sándwich", "sándwiches", Cosa, 0.08f}, {"naranja", "naranjas", Cosa, 0.08f},
        {"brócoli", "brócolis", Cosa, 0.12f}, {"zanahoria", "zanahorias", Cosa, 0.15f},
        {"pancho", "panchos", Cosa, 0.08f}, {"pizza", "pizzas", Cosa, 0.2f},
        {"rosquilla", "rosquillas", Cosa, 0.08f}, {"torta", "tortas", Cosa, 0.15f},
        {"silla", "sillas", Mueble, 0.9f}, {"sillón", "sillones", Mueble, 0.85f},
        {"planta", "plantas", Mueble, 0.7f}, {"cama", "camas", Mueble, 0.65f},
        {"mesa", "mesas", Mueble, 0.75f}, {"inodoro", "inodoros", Mueble, 0.75f},
        {"televisor", "televisores", Mueble, 0.6f}, {"notebook", "notebooks", Cosa, 0.23f},
        {"mouse", "mouses", Cosa, 0.04f}, {"control remoto", "controles remotos", Cosa, 0.17f},
        {"teclado", "teclados", Cosa, 0.14f}, {"celular", "celulares", Cosa, 0.15f},
        {"microondas", "microondas", Mueble, 0.3f}, {"horno", "hornos", Mueble, 0.85f},
        {"tostadora", "tostadoras", Cosa, 0.2f}, {"pileta de cocina", "piletas de cocina", Mueble, 0.2f},
        {"heladera", "heladeras", Mueble, 1.75f}, {"libro", "libros", Cosa, 0.22f},
        {"reloj", "relojes", Cosa, 0.3f}, {"florero", "floreros", Cosa, 0.3f},
        {"tijera", "tijeras", Cosa, 0.17f}, {"oso de peluche", "osos de peluche", Cosa, 0.35f},
        {"secador de pelo", "secadores de pelo", Cosa, 0.22f}, {"cepillo de dientes", "cepillos de dientes", Cosa, 0.18f}};
    return c;
}

// Los que casi nunca hay alrededor y el modelo confunde con otra cosa
inline bool rara(int i)
{
    return i == 4 || i == 10 || (i >= 29 && i <= 38 && i != 32 && i != 36);
}

inline const Clase &de(int i) { return todas()[size_t(i < 0 || i >= int(todas().size()) ? 0 : i)]; }

} // namespace Clases

#endif // VISION_CLASES_H

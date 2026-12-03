// Circuit.h
// -----------------------------------------------------------------------------
// Circuito de checkpoints (etapa 6): una serie de PUERTAS que el avion debe
// atravesar EN ORDEN. Este modulo se divide en dos partes, igual que el HUD:
//
//   * LOGICA (CPU puro, en Circuit.cpp): describe una puerta (Gate), detecta si
//     un segmento de vuelo la cruza (detect) y lleva el orden/avance del
//     circuito (Tracker). No toca OpenGL, por eso se puede probar en tests/.
//   * VISUAL (GPU, en CircuitVisual.cpp): la clase Circuit construye el marco
//     de cada puerta (cuatro barras) y lo entrega como RenderItem para dibujar
//     con el shader iluminado de la escena.
//
// QUE ES UNA PUERTA:
//   * Un rectangulo vertical en el espacio (dos postes + travesano arriba y
//     abajo) por el que el avion debe pasar. Queda definida por su centro (pos),
//     su direccion (normal, hacia el siguiente tramo), su ancho y su alto.
//   * El cruce se detecta contra el PLANO de la puerta: si el avion pasa de un
//     lado del plano al otro dentro de un paso del FDM, cruzo el plano. Para que
//     cuente como "atravesada", el punto de cruce debe quedar DENTRO de la
//     abertura (ancho x alto); si queda fuera, paso "por el costado".
//
// DECISIONES DE DISEÑO:
// ---------------------------------------------------------------
// [1] ¿Por que detectar contra el plano y no contra un volumen?
//     -> Una puerta es una abertura en un plano, no un volumen. Detectar el
//        cruce del plano (cambio de signo de la distancia) es exacto y barato;
//        despues solo hay que verificar que el punto de cruce quede dentro del
//        rectangulo (dos comparaciones por eje). Un volumen seria mas
//        permisivo de lo que la consigna pide (atravesar la puerta).
// [2] ¿Por que el Tracker solo mira la SIGUIENTE puerta?
//     -> Porque hay que validar el ORDEN. Si el avion cruza una puerta que no
//        es la siguiente, no avanza el circuito y se informa como "fuera de
//        orden". Asi un cruce valido avanza y uno desordenado no.
// [3] ¿Por que separar la deteccion (detect) del estado (Tracker)?
//     -> detect es una funcion pura sobre UNA puerta: facil de probar aislada.
//        El Tracker agrega el estado (cual es la siguiente) y decide el evento.
//        Es la misma separacion "datos / logica" que se usa en el resto.
// [4] El marco visual usa UN cubo unidad escalado por barra (en vez de una malla
//     por tamano de barra). El shader iluminado ya corrige normales bajo escala
//     no uniforme (uMatNormal), asi que una sola malla alcanza para postes y
//     travesanos de cualquier puerta.
// -----------------------------------------------------------------------------
#pragma once

#include <glm/glm.hpp>      // glm::vec3 / glm::mat4
#include <vector>           // std::vector
#include <cstddef>          // std::size_t

#include "Material.h"       // el color de cada puerta (para el visual)
#include "Mesh.h"           // la malla del marco (para el visual)
#include "RenderItem.h"     // la salida del visual hacia el dibujo

namespace circuito {

// Gate — una puerta del circuito (checkpoint).
struct Gate {
    glm::vec3 pos;       // centro de la puerta (coordenadas de mundo OpenGL)
    glm::vec3 normal;    // direccion UNITARIA hacia el siguiente tramo
    float width;         // ancho de la abertura (lateral), en metros
    float height;        // alto de la abertura (vertical), en metros
};

// Estado — que lugar ocupa una puerta en el avance del circuito (para pintarla).
enum class Estado {
    Pasada,     // ya se atraveso (violeta)
    Siguiente,  // la que hay que atravesar ahora (verde)
    Futura,     // todavia no toca (amarillo)
};

// color_estado: color que le corresponde a una puerta segun su estado.
// Es la UNICA fuente de verdad para el color: lo usan tanto los marcos 3D
// (CircuitVisual) como el minimapa del HUD, asi siempre coinciden.
glm::vec3 color_estado(Estado estado);

// Event — que ocurrio en un paso de simulacion del circuito.
enum class Event {
    None,        // nada relevante (no se cruzo ningun plano)
    Passed,      // se atraveso la puerta siguiente (en orden)
    Missed,      // se cruzo el plano de la siguiente, pero fuera de la abertura
    WrongOrder,  // se cruzo una puerta que NO era la siguiente
};

// Crossing — resultado de evaluar UNA puerta contra un segmento [prev, curr].
enum class Crossing {
    None,   // el segmento no cruza el plano de la puerta
    Plane,  // cruza el plano, pero fuera de la abertura
    Gate,   // cruza el plano DENTRO de la abertura (la atraveso)
};

// detect: evalua el cruce de una puerta por el segmento [prev, curr].
//   prev, curr : posiciones del avion (mundo) antes y despues de un paso.
Crossing detect(const Gate& gate, glm::vec3 prev, glm::vec3 curr);

// bearing_relativo: angulo en GRADOS desde el morro del avion hasta el objetivo,
// proyectado al plano horizontal. Positivo = el objetivo queda a la DERECHA del
// morro; negativo = a la izquierda. Devuelve un valor en [-180, 180].
//   desde        : posicion del avion (mundo).
//   orientacion  : matriz modelo->mundo del avion (para sacar morro y derecha).
//   objetivo     : posicion del punto al que se apunta (la proxima puerta).
float bearing_relativo(glm::vec3 desde, const glm::mat4& orientacion,
                       glm::vec3 objetivo);

// Tracker — lleva el avance del circuito (orden y deteccion). CPU puro.
class Tracker {
public:
    // Construye el tracker con las puertas en el ORDEN en que hay que pasarlas.
    explicit Tracker(const std::vector<Gate>& gates);

    // update: evalua un paso de vuelo y devuelve el evento correspondiente.
    // Avanza el indice interno cuando se pasa una puerta en orden.
    Event update(glm::vec3 prev, glm::vec3 curr);

    // Estado de avance (para mostrar progreso y decidir el fin del circuito).
    std::size_t next_index() const { return next_; }   // indice de la proxima puerta
    std::size_t passed() const { return next_; }       // cuantas ya se pasaron
    std::size_t total() const { return gates_.size(); }// total de puertas
    bool finished() const { return next_ >= gates_.size(); }

    // gates / next_gate: acceso a la definicion de las puertas.
    const std::vector<Gate>& gates() const { return gates_; }
    const Gate& next_gate() const { return gates_[next_]; }  // solo si !finished()

private:
    std::vector<Gate> gates_;   // copia local de las puertas
    std::size_t next_ = 0;      // indice de la puerta que toca atravesar
};

// Circuit — la REPRESENTACION VISUAL de las puertas (marcos de barras).
// Dueno de la malla compartida y de las matrices/materiales por barra.
class Circuit {
public:
    Circuit() = default;

    // Sin copias: la malla es dueno unico de sus recursos de GPU (como Mesh).
    Circuit(const Circuit&) = delete;
    Circuit& operator=(const Circuit&) = delete;

    // init: arma la malla de barra y calcula las matrices y materiales de cada
    // puerta (4 barras por puerta). Se puede volver a llamar (limpia lo previo).
    void init(const std::vector<Gate>& gates);

    // set_next: marca visualmente CUAL puerta es la siguiente. La puerta `next`
    // queda en amarillo brillante (destaca), las ya pasadas en gris apagado y
    // las futuras en gris claro. Asi el orden se ve en la escena: hay que volar
    // hacia la unica puerta amarilla. Si `next` es >= total, todas quedan grises.
    void set_next(std::size_t next);

    // collect: agrega un RenderItem por barra, listos para dibujar.
    void collect(std::vector<RenderItem>& items) const;

    // bar_count: cuantas barras hay en total (4 por puerta).
    std::size_t bar_count() const { return modelos_.size(); }

private:
    Mesh barra_;                     // un cubo unidad, escalado por barra
    std::vector<glm::mat4> modelos_; // una matriz de modelo por barra
    std::vector<Material> materiales_;// un material (color) por barra
    std::size_t num_puertas_ = 0;    // cuantas puertas (para indexar por barra)
};

} // namespace circuito

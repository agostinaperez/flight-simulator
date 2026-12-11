//el circuito se divide en la lógica (circuit.cpp, cpu) y la parte de gpu, visual (circuitVisual.cpp.) 
//el cruce se detecta conitra el plano de la puerta
#pragma once

#include <glm/glm.hpp>      // glm::vec3 / glm::mat4
#include <vector>           // std::vector
#include <cstddef>          // std::size_t

#include "Material.h"       // el color de cada puerta (para el visual)
#include "Mesh.h"           // la malla del marco (para el visual)
#include "RenderItem.h"     // la salida del visual hacia el dibujo

namespace circuito {

struct Gate {
    glm::vec3 pos;       // centro de la puerta (coordenadas de mundo OpenGL)
    glm::vec3 normal;    // direccion UNITARIA hacia el siguiente tramo
    float width;         // ancho de la abertura (lateral), en metros
    float height;        // alto de la abertura (vertical), en metros
};

enum class Estado {
    Pasada,     
    Siguiente,  
    Futura,     
};

// color que le corresponde a una puerta segun su estado
glm::vec3 color_estado(Estado estado);

// qué ocurrio en un paso de simulacion del circuito.
enum class Event {
    None,        // nada relevante (no se cruzo ningun plano)
    Passed,      // se atraveso la puerta siguiente (en orden)
    Missed,      // se cruzo el plano de la siguiente, pero fuera de la abertura
    WrongOrder,  // se cruzo una puerta que NO era la siguiente
};

// resultado de evaluar UNA puerta contra un segmento [prev, curr].
enum class Crossing {
    None,   // el segmento no cruza el plano de la puerta
    Plane,  // cruza el plano, pero fuera de la abertura
    Gate,   // cruza el plano DENTRO de la abertura (la atraveso)
};

// evalua el cruce de una puerta por el segmento [prev, curr]. prev, curr : posiciones del avion (mundo) antes y despues de un paso.
Crossing detect(const Gate& gate, glm::vec3 prev, glm::vec3 curr);

//lleva el avance del circuito (orden y deteccion). CPU puro.
class Tracker {
public:
    // Construye el tracker con las puertas en el orden q hay q pasarlas
    explicit Tracker(const std::vector<Gate>& gates);

    // evalua un paso de vuelo y devuelve el evento correspondiente. Avanza el indice interno cuando se pasa una puerta en orden.
    Event update(glm::vec3 prev, glm::vec3 curr);

    // Estado de avance (para mostrar progreso y decidir el fin del circuito).
    std::size_t next_index() const { return next_; }   // indice de la proxima puerta
    std::size_t passed() const { return next_; }       // cuantas ya se pasaron
    std::size_t total() const { return gates_.size(); }// total de puertas
    bool finished() const { return next_ >= gates_.size(); }

    // Acceso a las definiciones de las puerta
    const std::vector<Gate>& gates() const { return gates_; }

private:
    std::vector<Gate> gates_;   // copia local de las puertas
    std::size_t next_ = 0;      // indice de la puerta que toca atravesar
};

// la REPRESENTACION VISUAL de las puertas
// Dueño de la malla compartida y de las matrices/materiales por barra
class Circuit {
public:
    Circuit() = default;

    Circuit(const Circuit&) = delete;
    Circuit& operator=(const Circuit&) = delete;

    //arma la malla de barra y calcula las matrices y materiales de cada puerta 
    void init(const std::vector<Gate>& gates);

    // marca visualmente qpuerta es la siguiente
    void set_next(std::size_t next);

    // agrega un RenderItem por barra, listos para dibujar
    void collect(std::vector<RenderItem>& items) const;

    // cuantas barras hay en total
    std::size_t bar_count() const { return modelos_.size(); }

private:
    Mesh barra_;                     // un cubo unidad, escalado por barra. Cada barra desp usa una matriz de modelo para deformar ese cubo con una escala horizontal o vertical
    std::vector<glm::mat4> modelos_; // una matriz de modelo por barra
    std::vector<Material> materiales_;// un material (color) por barra
    std::size_t num_puertas_ = 0;    // cuantas puertas (para indexar por barra)
};

} 

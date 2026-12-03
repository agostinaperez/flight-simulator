// CircuitVisual.cpp — la parte VISUAL del circuito (dueña de la malla del marco).
//
// Aca SI se toca OpenGL (a traves de Mesh). Construye una sola malla de cubo
// unidad y, por cada puerta, cuatro matrices de modelo (dos postes + travesano
// superior e inferior) escalando esa malla. El color de cada puerta va en el
// material de sus barras. Todo se entrega como RenderItem para dibujar con el
// shader iluminado de la escena (el mismo que usa el avion).

#include "Circuit.h"

#include <glm/gtc/matrix_transform.hpp>  // glm::translate / scale

#include "Primitives.h"                  // primitives::cube

namespace {

// Grosor de las barras del marco (postes y travesanos), en metros.
constexpr float kGrosor = 2.5f;

// Brillo especular suave para las barras (ks y ns del material).
const glm::vec3 kSpecular(0.15f);
constexpr float kNBrillo = 8.0f;

// orientacion_puerta: matriz que lleva del sistema de la puerta al mundo.
// La puerta define su propia base: X = lateral (derecha), Y = arriba, Z = normal
// (hacia adelante). glm::mat3(col0, col1, col2) arma la rotacion con esas
// columnas; mat4(mat3) la embebe en una matriz de modelo.
glm::mat4 orientacion_puerta(const circuito::Gate& gate) {
    const glm::vec3 adelante = glm::normalize(gate.normal);
    const glm::vec3 arriba(0.0f, 1.0f, 0.0f);
    const glm::vec3 lateral = glm::normalize(glm::cross(arriba, adelante));
    return glm::mat4(glm::mat3(lateral, arriba, adelante));
}

} // namespace

namespace circuito {

// -----------------------------------------------------------------------------
// init: arma la malla y las matrices/materiales de cada puerta.
// -----------------------------------------------------------------------------
void Circuit::init(const std::vector<Gate>& gates) {
    modelos_.clear();
    materiales_.clear();
    num_puertas_ = gates.size();

    // Una sola malla de cubo unidad; el tamano real de cada barra sale de la
    // escala de su matriz de modelo (el shader corrige las normales con la
    // matriz normal, ver Circuit.h decision [4]).
    barra_.load(primitives::cube());

    for (const Gate& gate : gates) {
        const glm::mat4 a_puerta = glm::translate(glm::mat4(1.0f), gate.pos) *
                                   orientacion_puerta(gate);
        // El color definitivo se fija en set_next(); aca se usa el de "futura".
        const Material material{color_estado(Estado::Futura), kSpecular, kNBrillo};

        const float w2 = gate.width * 0.5f;
        const float h2 = gate.height * 0.5f;

        // Una barra se define por su OFFSET en el sistema de la puerta y por su
        // ESCALA (dimensiones). Postes verticales y travesanos horizontales.
        struct Barra {
            glm::vec3 offset;
            glm::vec3 escala;
        };
        const Barra barras[] = {
            // poste izquierdo
            { glm::vec3(-w2, 0.0f, 0.0f), glm::vec3(kGrosor, gate.height, kGrosor) },
            // poste derecho
            { glm::vec3( w2, 0.0f, 0.0f), glm::vec3(kGrosor, gate.height, kGrosor) },
            // travesano superior
            { glm::vec3(0.0f,  h2, 0.0f), glm::vec3(gate.width, kGrosor, kGrosor) },
            // travesano inferior
            { glm::vec3(0.0f, -h2, 0.0f), glm::vec3(gate.width, kGrosor, kGrosor) },
        };

        for (const Barra& barra : barras) {
            // M = T(pos) * R(base) * T(offset) * S(escala): primero se escala el
            // cubo, despues se lo corre dentro de la puerta, se lo orienta y se
            // lo lleva a su lugar del mundo.
            glm::mat4 modelo = a_puerta;
            modelo = glm::translate(modelo, barra.offset);
            modelo = glm::scale(modelo, barra.escala);
            modelos_.push_back(modelo);
            materiales_.push_back(material);
        }
    }

    // Estado inicial: la primera puerta es la siguiente (verde).
    set_next(0);
}

// -----------------------------------------------------------------------------
// set_next: pinta cada puerta segun su estado (siguiente / pasada / futura).
// -----------------------------------------------------------------------------
void Circuit::set_next(std::size_t next) {
    // Cada puerta aporta 4 barras consecutivas en modelos_ y materiales_.
    for (std::size_t g = 0; g < num_puertas_; ++g) {
        Estado estado;
        if (g == next) {
            estado = Estado::Siguiente;  // verde: la que hay que pasar
        } else if (g < next) {
            estado = Estado::Pasada;     // violeta: ya se paso
        } else {
            estado = Estado::Futura;     // amarillo: todavia no toca
        }
        const glm::vec3 color = color_estado(estado);
        for (std::size_t b = 0; b < 4; ++b) {
            materiales_[g * 4 + b].kd = color;
        }
    }
}

// -----------------------------------------------------------------------------
// collect: entrega un RenderItem por barra.
// -----------------------------------------------------------------------------
void Circuit::collect(std::vector<RenderItem>& items) const {
    items.clear();
    items.reserve(modelos_.size());
    for (std::size_t i = 0; i < modelos_.size(); ++i) {
        RenderItem item;
        item.mesh = &barra_;          // la malla compartida (prestada)
        item.model = modelos_[i];     // la transformacion ya compuesta
        item.material = materiales_[i]; // el color de la puerta
        items.push_back(item);
    }
}

} // namespace circuito

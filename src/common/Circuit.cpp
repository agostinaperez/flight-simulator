// No toca la GPU
#include "Circuit.h"

#include <algorithm>   // std::max
#include <cmath>       // std::abs

namespace {

// Eje "arriba" del mundo (las puertas son rectangulos verticales).
const glm::vec3 kUp(0.0f, 1.0f, 0.0f);

}

namespace circuito {

glm::vec3 color_estado(Estado estado) {
    switch (estado) {
        case Estado::Siguiente:
            return glm::vec3(0.20f, 0.90f, 0.25f);  // verde: la que hay que pasar
        case Estado::Pasada:
            return glm::vec3(0.65f, 0.25f, 0.90f);  // violeta: ya atravesada
        default:
            return glm::vec3(1.0f, 0.85f, 0.15f);   // amarillo: futura
    }
}

// evalua si el segmento [prev, curr] cruza la puerta.
Crossing detect(const Gate& gate, glm::vec3 prev, glm::vec3 curr) {
    // Distancia CON SIGNO de cada extremo al plano de la puerta. El plano pasa por gate.pos y su normal es gate.normal (unitaria).
    const float s_prev = glm::dot(prev - gate.pos, gate.normal);
    const float s_curr = glm::dot(curr - gate.pos, gate.normal);

    // Si el producto es positivo, ambos extremos estan del MISMO lado del plano o uno es 0, o sea q no crucé
    if (s_prev * s_curr > 0.0f) {
        return Crossing::None;
    }

    // Hubo cruce del plano (cambio de signo). Interpolo sobre el segmento para hallar el punto EXACTO donde el avion toco el plano
    //necesito saberlo para ver si cortó con el plano pero adentro o afuera de la puerta digamos
    const float t = s_prev / (s_prev - s_curr);
    const glm::vec3 punto = prev + t * (curr - prev);

    // Ejes lateral es horizontal y perpendicular al normal, vertical es el eje arriba del mundo. Un punto esta DENTRO de la puerta
    // si sus dos coordenadas caen dentro de la mitad del ancho/alto.
    const glm::vec3 lateral = glm::normalize(glm::cross(kUp, gate.normal));
    const float dx = glm::dot(punto - gate.pos, lateral);
    const float dy = glm::dot(punto - gate.pos, kUp);

    const bool dentro =
        std::abs(dx) <= gate.width * 0.5f &&
        std::abs(dy) <= gate.height * 0.5f;

    return dentro ? Crossing::Gate : Crossing::Plane;
}

//avance en orden del circuito.
Tracker::Tracker(const std::vector<Gate>& gates) : gates_(gates) {}

Event Tracker::update(glm::vec3 prev, glm::vec3 curr) {
    // Circuito completo
    if (finished()) {
        return Event::None;
    }

    //La puerta que toca atravesar.
    const Crossing cruce = detect(gates_[next_], prev, curr);
    if (cruce == Crossing::Gate) {
        ++next_;                  // paso la puerta en orden: avanzo.
        return Event::Passed;
    }
    if (cruce == Crossing::Plane) {
        return Event::Missed;     // cruzo el plano pero por fuera de la abertura.
    }

    // Fuera de orden: se cruzo (bien) una puerta que no es la próxima
    for (std::size_t i = 0; i < gates_.size(); ++i) {
        if (i == next_) {
            continue;
        }
        if (detect(gates_[i], prev, curr) == Crossing::Gate) {
            return Event::WrongOrder;
        }
    }

    return Event::None;
}

}

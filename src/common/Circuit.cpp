// Circuit.cpp — la LOGICA del circuito (CPU puro, sin OpenGL).
//
// Aca vive la deteccion de cruce de puertas (detect) y el avance en orden
// (Tracker). No toca la GPU: se puede probar en tests/ sin contexto ni ventana.
// La parte visual esta en CircuitVisual.cpp.

#include "Circuit.h"

#include <algorithm>   // std::max
#include <cmath>       // std::abs

namespace {

// Eje "arriba" del mundo (las puertas son rectangulos verticales).
const glm::vec3 kUp(0.0f, 1.0f, 0.0f);

} // namespace

namespace circuito {

// -----------------------------------------------------------------------------
// color_estado: color de una puerta segun su estado.
// -----------------------------------------------------------------------------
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

// -----------------------------------------------------------------------------
// detect: evalua si el segmento [prev, curr] cruza la puerta.
// -----------------------------------------------------------------------------
Crossing detect(const Gate& gate, glm::vec3 prev, glm::vec3 curr) {
    // Distancia CON SIGNO de cada extremo al plano de la puerta. El plano pasa
    // por gate.pos y su normal es gate.normal (unitaria).
    const float s_prev = glm::dot(prev - gate.pos, gate.normal);
    const float s_curr = glm::dot(curr - gate.pos, gate.normal);

    // Si el producto es positivo, ambos extremos estan del MISMO lado del plano
    // (o uno es cero sin haber "cruzado"): no hubo cruce del plano.
    if (s_prev * s_curr > 0.0f) {
        return Crossing::None;
    }

    // Hubo cruce del plano (cambio de signo). Interpolo sobre el segmento para
    // hallar el punto EXACTO donde el avion toco el plano.
    const float t = s_prev / (s_prev - s_curr);
    const glm::vec3 punto = prev + t * (curr - prev);

    // Ejes de la abertura: "lateral" es horizontal y perpendicular al normal;
    // "vertical" es el eje arriba del mundo. Un punto esta DENTRO de la puerta
    // si sus dos coordenadas caen dentro de la mitad del ancho/alto.
    const glm::vec3 lateral = glm::normalize(glm::cross(kUp, gate.normal));
    const float dx = glm::dot(punto - gate.pos, lateral);
    const float dy = glm::dot(punto - gate.pos, kUp);

    const bool dentro =
        std::abs(dx) <= gate.width * 0.5f &&
        std::abs(dy) <= gate.height * 0.5f;

    return dentro ? Crossing::Gate : Crossing::Plane;
}

// -----------------------------------------------------------------------------
// bearing_relativo: angulo desde el morro hasta el objetivo (horizontal).
// -----------------------------------------------------------------------------
float bearing_relativo(glm::vec3 desde, const glm::mat4& orientacion,
                       glm::vec3 objetivo) {
    // Vector desde el avion al objetivo, proyectado al plano horizontal (Y = 0).
    const glm::vec3 hacia = objetivo - desde;
    glm::vec3 hacia_h(hacia.x, 0.0f, hacia.z);
    const float largo = glm::length(hacia_h);
    if (largo < 1.0e-5f) {
        return 0.0f;   // el objetivo esta justo encima/abajo: sin demora definida
    }
    hacia_h /= largo;

    // Morro (-Z del modelo) y derecha (+X del modelo), proyectados al horizontal.
    glm::vec3 morro = glm::vec3(orientacion * glm::vec4(0.0f, 0.0f, -1.0f, 0.0f));
    glm::vec3 derecha = glm::vec3(orientacion * glm::vec4(1.0f, 0.0f, 0.0f, 0.0f));
    morro.y = 0.0f;
    derecha.y = 0.0f;
    morro = glm::normalize(morro);
    derecha = glm::normalize(derecha);

    // Proyecciones: adelante (dot con el morro) y a la derecha (dot con derecha).
    const float adelante = glm::dot(hacia_h, morro);
    const float costado = glm::dot(hacia_h, derecha);

    // atan2(costado, adelante): angulo con signo, positivo hacia la derecha.
    return std::atan2(costado, adelante) * 180.0f / 3.14159265f;
}

// -----------------------------------------------------------------------------
// Tracker — avance en orden del circuito.
// -----------------------------------------------------------------------------
Tracker::Tracker(const std::vector<Gate>& gates) : gates_(gates) {}

Event Tracker::update(glm::vec3 prev, glm::vec3 curr) {
    // Circuito completo: no hay nada mas que detectar.
    if (finished()) {
        return Event::None;
    }

    // 1) La puerta que toca atravesar.
    const Crossing cruce = detect(gates_[next_], prev, curr);
    if (cruce == Crossing::Gate) {
        ++next_;                  // paso la puerta en orden: avanzo.
        return Event::Passed;
    }
    if (cruce == Crossing::Plane) {
        return Event::Missed;     // cruzo el plano pero por fuera de la abertura.
    }

    // 2) Fuera de orden: se cruzo (bien) una puerta que NO es la siguiente.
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

} // namespace circuito

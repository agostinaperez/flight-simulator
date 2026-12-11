#include "GroundContact.h"

#include <cmath>
#include <stdexcept>

#include "FlightData.h"

GroundContact::GroundContact(const terreno::Alturas& alturas,
                             unsigned int celdas, float paso,
                             glm::vec2 origen_xz, float altura_base)
    // Guarda con qué terreno va a trabajar y dónde está colocado en el mundo.
    // alturas_ referencia las alturas del relieve; celdas_ y paso_ describen
    // el tamaño de la grilla; origen_xz_ y altura_base_ la ubican.
    : alturas_(alturas),
      celdas_(celdas),
      paso_(paso),
      origen_xz_(origen_xz),
      altura_base_(altura_base) {
    if (celdas_ == 0U || !std::isfinite(paso_) || paso_ <= 0.0f) {
        throw std::invalid_argument(
            "GroundContact: la grilla debe tener celdas y paso positivo.");
    }
}

bool GroundContact::resolve(dlfdm::AircraftState& estado,
                            float despeje) const {
    // El despeje es cuánto quiero mantener el avión por encima del suelo.
    if (!std::isfinite(despeje) || despeje < 0.0f) {
        throw std::invalid_argument(
            "GroundContact::resolve: el despeje debe ser finito y no negativo.");
    }

    // El simulador guarda la posición en coordenadas NED; la paso a las
    // coordenadas del mundo que usa el terreno (X derecha, Y arriba, Z profundidad).
    const FlightData posicion = to_world(estado);
    if (!std::isfinite(posicion.position.x) ||
        !std::isfinite(posicion.position.y) ||
        !std::isfinite(posicion.position.z)) {
        throw std::runtime_error(
            "GroundContact::resolve: la posición del avión no es finita.");
    }

    // Convierto la posición del avión de metros del mundo a coordenadas de la
    // grilla: columna para X, fila para Z. Cada paso de grilla mide paso_ metros
    const float columna = (posicion.position.x - origen_xz_.x) / paso_;
    const float fila = (posicion.position.z - origen_xz_.y) / paso_;
    // La grilla tiene celdas_ intervalos y celdas_ + 1 vértices por lado, así que el último punto tiene coordenada celdas_.
    const float maximo = static_cast<float>(celdas_);
    const bool dentro_de_grilla =
        columna >= 0.0f && columna <= maximo &&
        fila >= 0.0f && fila <= maximo;
    // Si está adentro busco la altura del relieve justo abajo del avión sino uso el terreno plano de altura base
    const float desnivel = dentro_de_grilla
        ? terreno::height_at(celdas_, alturas_, fila, columna)
        : 0.0f;
    // Altura real del suelo
    const float altura_suelo = altura_base_ + desnivel;
    // Altura mínima permitida para el centro del avión, sumando el despeje pedido.
    const float altura_minima = altura_suelo + despeje;

    if (posicion.position.y >= altura_minima) {
        return false;
    }

    // El avión está atravesando el suelo así q lo subo hasta la altura mínima
    // En NED, Z positiva apunta hacia abajo, por eso guardo el negativo
    estado.inertial_position.z = -altura_minima;

    // Para corregir solo la velocidad que lo empuja contra el suelonecesito la velocidad en coordenadas NED
    // los valores son cosenos y senos de la orientación actual del avión.
    const float cp = std::cos(estado.phi);
    const float sp = std::sin(estado.phi);
    const float ct = std::cos(estado.theta);
    const float st = std::sin(estado.theta);
    const float cy = std::cos(estado.psi);
    const float sy = std::sin(estado.psi);
    // Esta matriz rota un vector desde los ejes del avión (cuerpo) a los ejes NED.
    const glm::mat3 cuerpo_a_ned(
        ct * cy, sp * st * cy - cp * sy, cp * st * cy + sp * sy,
        ct * sy, sp * st * sy + cp * cy, cp * st * sy - sp * cy,
        -st,     sp * ct,                cp * ct);
    // La velocidad original está medida según los ejes del avión; la convierto a ned
    glm::vec3 velocidad_ned = cuerpo_a_ned * estado.body_velocity;

    // En NED, una velocidad Z positiva significa que el avión baja.
    // La anulo para que no siga metiéndose en el suelo
    if (velocidad_ned.z > 0.0f) {
        velocidad_ned.z = 0.0f;
        // Devuelvo la velocidad corregida a los ejes que espera el simulador
        estado.body_velocity = glm::transpose(cuerpo_a_ned) * velocidad_ned;
    }
    return true;
}

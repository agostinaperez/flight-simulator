#include "CameraSystem.h"

#include <glm/gtc/matrix_transform.hpp>  // glm::lookAt / perspective / radians
#include <cmath>                         // std::sin / std::cos
#include <algorithm>                     // std::min / std::max (acotes)
#include <iostream>                      // std::cout (reportes)

namespace {

// Vista ORBITAL
// Límite del pitch: 0.9 * pi/2. Evita que la cámara quede EXACTAMENTE sobre el
// eje vertical, caso en el que la dirección de vista y el vector "up" quedan
// colineales y el producto vectorial de lookAt se anula (matriz indefinida).
constexpr float kMaxPitch = 0.9f * 1.57079632679f;  // ~81° (0.9 * pi/2)

// Acotes de la distancia al objetivo. Un mínimo > 0 para que la cámara no
// traspase al avión, y un máximo para no perderlo de vista al alejarse.
constexpr float kDistMin = 2.0f;
constexpr float kDistMax = 6000.0f;

// Vector "arriba" del mundo para la vista orbital. La escena usa Y hacia arriba.
const glm::vec3 kUpMundo(0.0f, 1.0f, 0.0f);

// persecución
// La cámara se coloca atrás del avión (en contra del morro) y un poco por
// encima, todo en el sistema del propio avión. Los valores se eligen en metros
constexpr float kDistPersecucion = 30.0f;  // [m] cuánto atrás queda la cámara
constexpr float kAlturaPersecucion = 10.0f;// [m] cuánto por encima queda la cámara
constexpr float kMiraAdelante = 12.0f;     // [m] punto adelante del morro al que apunta

// cabina, el ojo del piloto un poco adelante y por encima del punto de referencia (el CDG),
// para simular que se mira por encima del panel. El morro del modelo queda a
// unos 3.2 m por adelante del CDG (0.4 * 8 m), así que sigue a la vista.
constexpr float kDelanteCabina = 1.0f;  // [m] adelante del CDG
constexpr float kArribaCabina  = 1.0f;  // [m] por encima del CDG

// Vectores base del MODELO de la aeronave, +Z va de la nariz a la cola, por eso el morro apunta a -Z.
const glm::vec4 kMorroModelo(0.0f, 0.0f, -1.0f, 0.0f);  // "adelante" en el modelo
const glm::vec4 kArribaModelo(0.0f, 1.0f, 0.0f, 0.0f);  // "arriba" en el modelo

constexpr const char* kNombreModos[] = {"orbital", "persecucion", "cabina"};

} 

CameraSystem::CameraSystem(int width, int height) {
    set_viewport(width, height);   // calcula aspect + proyección inicial
    std::cout << "[CameraSystem] vista inicial: " << mode_name() << '\n';
}

void CameraSystem::set_viewport(int width, int height) {
    // al minimizar, GLFW puede reportar alto 0 (o negativo). Con alto 0 el aspect = width/0 quedaría indefinido (división por cero) y la
    // proyección rota. Acá se usa 1 como valor de guardia
    const int alto_seguro = (height > 0) ? height : 1;

    // aspect = ancho / alto del framebuffer. De él sale el ángulo de visión
    // horizontal: tan(θw/2) = aspect · tan(θh/2).
    const float aspect = static_cast<float>(width) / static_cast<float>(alto_seguro);

    // glm::perspective(fovy (field of view on the y-axis), aspect, near, far). fovy va en RADIANES.
    // near y far definen el volumen de visión (frustum) en unidades de escena:
    // lo que quede fuera de [near, far] se recorta (clipping).
    data_.projection = glm::perspective(fovy_, aspect, near_, far_);
}

void CameraSystem::update(glm::vec3 pos_avion, const glm::mat4& orientacion_avion,
                          const CameraCommand& cmd) {
    switch (modo_) {
        case CameraMode::Orbital:
            update_orbital(pos_avion, cmd);
            break;
        case CameraMode::Chase:
            update_chase(pos_avion, orientacion_avion);
            break;
        case CameraMode::Cockpit:
            update_cockpit(pos_avion, orientacion_avion);
            break;
    }
}

void CameraSystem::cycle_mode() {
    switch (modo_) {
        case CameraMode::Orbital:  modo_ = CameraMode::Chase;    break;
        case CameraMode::Chase:    modo_ = CameraMode::Cockpit;  break;
        case CameraMode::Cockpit:  modo_ = CameraMode::Orbital;  break;
    }
    std::cout << "[CameraSystem] vista: " << mode_name() << '\n';
}

const char* CameraSystem::mode_name() const {
    return kNombreModos[static_cast<int>(modo_)];
}

// acumula los deltas del usuario y recalcula la matriz de VISTA.
void CameraSystem::update_orbital(glm::vec3 pos_avion, const CameraCommand& cmd) {
    yaw_       += cmd.yaw_delta;
    pitch_     += cmd.pitch_delta;
    distancia_ += cmd.dist_delta;

    pitch_     = std::max(-kMaxPitch, std::min(kMaxPitch, pitch_));  
    distancia_ = std::max(kDistMin,   std::min(kDistMax,   distancia_));

    // 3) Pasaje de esféricas a cartesianas para la posición de la cámara (eye).
    //    Con los ángulos definidos como:
    //      x = d·cos(θ)·cos(ψ)   (θ = pitch, ψ = yaw)
    //      y = d·sin(θ)          (vertical)
    //      z = d·cos(θ)·sin(ψ)
    //    El eye sale de sumarle ese offset al objetivo: la cámara siempre orbita
    //    alrededor del punto al que mira.
    const float x = distancia_ * std::cos(pitch_) * std::cos(yaw_);
    const float y = distancia_ * std::sin(pitch_);
    const float z = distancia_ * std::cos(pitch_) * std::sin(yaw_);
    const glm::vec3 eye = pos_avion + glm::vec3(x, y, z);

    // La matriz de VISTA: glm::lookAt(eye, centro, up).
    //    Mira siempre al objetivo. Como el pitch está acotado, la dirección de
    //    vista y "up" nunca son colineales y lookAt queda bien definido.
    data_.view = glm::lookAt(eye, pos_avion, kUpMundo);
}

// cámara detrás y arriba del avión, montada sobre su orientación.
void CameraSystem::update_chase(glm::vec3 pos_avion, const glm::mat4& orientacion) {
    // Saco de la matriz de orientación el vector del morro (adelante) y el arriba del avión, ya en coordenadas de mundo.
    //La matriz transforma del modelo al mundo, así q la aplico a los vectores base del modelo. El componente w = 0 descarta la
    //traslación (que en orientacion es cero igual).
    const glm::vec3 morro = glm::normalize(
        glm::vec3(orientacion * kMorroModelo));
    const glm::vec3 arriba = glm::normalize(
        glm::vec3(orientacion * kArribaModelo));

    // La cámara queda atrás (en contra del morro) y por encima del avión.
    const glm::vec3 eye = pos_avion
        - morro * kDistPersecucion
        + arriba * kAlturaPersecucion;

    // Apunta a un punto más adelante del morro: el avión queda encuadrado un poco por abajo del centro de la pantalla, dejando ver hacia dónde va.
    const glm::vec3 objetivo = pos_avion + morro * kMiraAdelante;

    // lookAt con el "up" del propio avión: la vista SE INCLINA con la aeronave (acompaña bancos y loop). forward y up del cuerpo son
    // ortogonales, así que la dirección de vista (forward·const1 - up·const2) nunca queda paralela a up
    data_.view = glm::lookAt(eye, objetivo, arriba);
}

// cámara en el ojo del piloto, mirando al morro
void CameraSystem::update_cockpit(glm::vec3 pos_avion, const glm::mat4& orientacion) {
    //Mismos dos vectores que en la persecución
    const glm::vec3 morro = glm::normalize(
        glm::vec3(orientacion * kMorroModelo));
    const glm::vec3 arriba = glm::normalize(
        glm::vec3(orientacion * kArribaModelo));

    //El ojo del piloto va un poco adelante y por encima del CDG
    const glm::vec3 eye = pos_avion
        + morro * kDelanteCabina
        + arriba * kArribaCabina;

    // La vista mira al morro, eye + morro. El "up" es el del avión
    data_.view = glm::lookAt(eye, eye + morro, arriba);
}

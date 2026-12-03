#include "InputHandler.h"

#include <GLFW/glfw3.h>

#include <algorithm>
#include <cmath>

namespace {
// Tasas de deflexion comparables a las del otro simulador (grados por segundo).
constexpr float kElevatorRate = glm::radians(30.0f);
constexpr float kAileronRate = glm::radians(45.0f);
constexpr float kRudderRate = glm::radians(30.0f);
constexpr float kThrottleRate = 1.0f;

// El otro proyecto acerca cada mando un 10% al trim por cuadro. Se usa 60 Hz
// como referencia, y se ajusta el factor segun dt para que no dependa de FPS.
constexpr float kCenteringFractionAt60Hz = 0.1f;
constexpr float kCenteringReferenceHz = 60.0f;

} // namespace sin nombre para q solo se usen en este archivo

InputHandler::InputHandler() { //configuro los límites iniciales de los mandos, pasando de grados a radianes. 
    //set_limits puede sobreescribir esto
    min_elevator_ = glm::radians(-25.0f);
    max_elevator_ = glm::radians(15.0f);
    min_aileron_ = glm::radians(-20.0f);
    max_aileron_ = glm::radians(20.0f);
    max_rudder_ = glm::radians(30.0f);
}

//lo llamo 1 vez por cada cuadro
void InputHandler::update(GLFWwindow* window, float dt) {
    //dt es el tiempo transcurrido desde el cuadro anterior, en segundos. Me fijo q sea válido, y limito saltos bruscos
    //en los mandos desp de por ejemplo una pausa
    const float elapsed = std::isfinite(dt) ? std::clamp(dt, 0.0f, 0.25f) : 0.0f;

    //USO LOS CONTROLS DE LA LIBRERÍA dlfdm
    
    // W tira del baston (morro arriba) y S lo empuja (morro abajo).
    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) {
        controls_.elevator -= kElevatorRate * elapsed;
    }
    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) {
        controls_.elevator += kElevatorRate * elapsed;
    }

    // A y D desplazan el baston lateralmente (alabeo).
    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) {
        controls_.aileron += kAileronRate * elapsed;
    }
    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) {
        controls_.aileron -= kAileronRate * elapsed;
    }

    // Las flechas laterales mueven el timon; arriba/abajo cambian la potencia.
    if (glfwGetKey(window, GLFW_KEY_LEFT) == GLFW_PRESS) {
        controls_.rudder += kRudderRate * elapsed;
    }
    if (glfwGetKey(window, GLFW_KEY_RIGHT) == GLFW_PRESS) {
        controls_.rudder -= kRudderRate * elapsed;
    }
    if (glfwGetKey(window, GLFW_KEY_UP) == GLFW_PRESS) {
        controls_.throttle += kThrottleRate * elapsed;
    }
    if (glfwGetKey(window, GLFW_KEY_DOWN) == GLFW_PRESS) {
        controls_.throttle -= kThrottleRate * elapsed;
    }

    // Auto-centrado proporcional: las superficies vuelven al trim al soltar
    // la tecla. La potencia no se centra y conserva el valor elegido.
    const float factor_centrado = 1.0f - std::pow(
        1.0f - kCenteringFractionAt60Hz,
        elapsed * kCenteringReferenceHz);
    auto centrar = [&](float& mando, float neutro) {
        mando += (neutro - mando) * factor_centrado;
        if (std::abs(mando - neutro) < 1.0e-4f) {
            mando = neutro;
        }
    };
    const bool elevator_mantenido = glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS;
    if (!elevator_mantenido) {
        centrar(controls_.elevator, neutral_.elevator);
    }

    const bool aileron_mantenido = glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS;
    if (!aileron_mantenido) {
        centrar(controls_.aileron, neutral_.aileron);
    }

    const bool rudder_mantenido = glfwGetKey(window, GLFW_KEY_LEFT) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_RIGHT) == GLFW_PRESS;
    if (!rudder_mantenido) {
        centrar(controls_.rudder, neutral_.rudder);
    }

    // Los comandos quedan dentro de los limites del modelo de aeronave.
    controls_.elevator = std::clamp(controls_.elevator, min_elevator_, max_elevator_);
    controls_.aileron = std::clamp(controls_.aileron, min_aileron_, max_aileron_);
    controls_.rudder = std::clamp(controls_.rudder, -max_rudder_, max_rudder_);
    controls_.throttle = std::clamp(controls_.throttle, 0.0f, 1.0f);
}

void InputHandler::on_key(int key, int action) {
    // Los comandos discretos responden una sola vez al presionar la tecla.
    if (action == GLFW_PRESS && key == GLFW_KEY_SPACE) {
        paused_ = !paused_;
    }
}

void InputHandler::set_controls(const dlfdm::ControlInputs& controls) {
    controls_ = controls;
    controls_.elevator = std::clamp(controls_.elevator, min_elevator_, max_elevator_);
    controls_.aileron = std::clamp(controls_.aileron, min_aileron_, max_aileron_);
    controls_.rudder = std::clamp(controls_.rudder, -max_rudder_, max_rudder_);
    controls_.throttle = std::clamp(controls_.throttle, 0.0f, 1.0f);
}

void InputHandler::set_neutral(const dlfdm::ControlInputs& neutral) {
    neutral_ = neutral;
}

void InputHandler::set_limits(const dlfdm::AircraftParameters& parameters) {
    min_elevator_ = parameters.min_elevator;
    max_elevator_ = parameters.max_elevator;
    min_aileron_ = parameters.min_aileron;
    max_aileron_ = parameters.max_aileron;
    max_rudder_ = parameters.max_rudder;
    set_controls(controls_);
}

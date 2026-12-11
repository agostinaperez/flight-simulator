//el admin del estado de la cámara. no lee el mouse, ni dibuja ni usa OpenGL. guarda el estado de la vista activa,
//recibe los deltas del usuario (CameraCommand) y la pose de la aeronave, calcula la matriz de VISTA con glm::lookAt según el modo activo, y
// calcula/actualiza la matriz de PROYECCIÓN con glm::perspective.
//
// Por qué agrupar esto en un módulo (en vez de dejarlo en el main):
//El resto del programa no necesita saber qué tipo de cámara es, solo pide, por cuadro, el par de matrices
// (CameraData) para completar el proceso de proyección, por eso dejo todo acá y no en main

//  Orbital: la cámara gira alrededor del avión (yaw/pitch/distancia). Es la  vista para inspeccionar la escena y la actitud del avión desde afuera.
//  Persecución: la cámara sigue al avión desde atrás y arriba, mirándolo. Se monta sobre la orientación de la aeronave, así que "acompaña" las
//  maniobras (bancos, loop) mostrando la actitud desde un punto externo.
//Cabina: la cámara se coloca en el ojo del piloto (dentro de la cabina) y mira hacia el morro
//     de lo esperado y todo cae fuera del frustum
// [4] El pitch de la vista orbital se acota a +-0.9·(π/2). En ±π/2 la cámara
//     quedaría JUSTO sobre el eje vertical, con la dirección de vista y el
//     vector "up" colineales: el producto vectorial interno de lookAt se hace
//     cero y la matriz queda indefinida (salto de imagen). Acotar antes evita
//     el caso degenerado. Las vistas de persecución y cabina NO tienen este
//     problema: su "up" es el vector arriba del avión, que por ser una matriz
//     de rotación propia NUNCA es paralelo a la dirección de vista (forward y
//     up del cuerpo son ortogonales y la rotación preserva la ortogonalidad).
#pragma once     
#include <glm/glm.hpp>               

#include "CameraData.h"              
#include "CameraCommand.h"      

enum class CameraMode {
    Orbital,  
    Chase,    
    Cockpit,   
};

class CameraSystem {
public:
    // el constructorguarda el tamaño inicial de la ventana y arma la proyección inicial (aspect = width/height). Sin estado de órbita aún (valores por
    // defecto de yaw/pitch/distancia) y en modo Orbital.
    CameraSystem(int width, int height);

    // recalcula, por cuadro, la matriz de VISTA según el modo activo.
    //   pos_avion           : dónde está el objetivo (punto de referencia del avión).
    //   orientacion_avion   : matriz modelo->mundo de la aeronave. 
    //   cmd                 : los deltas del usuario (yaw/pitch/dist) de este
    //                         cuadro. Solo la vista orbital los consume.
    // update recibe la matriz de orientación y no los ángulos porque la vista de persecución y cabina necesitan la dirección
    //del morro y el vector up del avión en el mundo, y ambos salen de esa matriz. Pasar los ángulos haría tener q reconstruir la matriz duplicando lógica
    void update(glm::vec3 pos_avion, const glm::mat4& orientacion_avion,
                const CameraCommand& cmd);

    // al redimensionar la ventana, recalcula la PROYECCIÓN con el nuevo aspect (el fov, near y far no cambian)
    void set_viewport(int width, int height);

    // avanza al modo siguiente
    void cycle_mode();

    CameraMode mode() const { return modo_; }

    const char* mode_name() const;

    // el par de matrices (view + projection) para mandar al shader.
    const CameraData& data() const { return data_; }

private:
    // Calcula la vista ORBITAL: posiciona la cámara sobre la esfera alrededor
    // del avión (yaw/pitch/distancia) y mira al avión con "up" de mundo.
    void update_orbital(glm::vec3 pos_avion, const CameraCommand& cmd);

    // Calcula la vista de PERSECUCIÓN: cámara atrás y arriba del avión, montada
    // sobre su orientación, mirando un punto algo más adelante del morro.
    void update_chase(glm::vec3 pos_avion, const glm::mat4& orientacion);

    // Calcula la vista de CABINA: cámara en el ojo del piloto, mirando al morro.
    void update_cockpit(glm::vec3 pos_avion, const glm::mat4& orientacion);

    CameraMode modo_ = CameraMode::Orbital;  // vista activa (arranca en orbital)

    // Estado de la órbita (los tres números que describen a la cámara orbital).
    float yaw_       = 0.0f;   // [rad] longitud sobre la órbita
    float pitch_     = 0.0f;   // [rad] latitud (acotada, ver decisión [4])
    float distancia_ = 35.0f;  // [m] distancia inicial para encuadrar el avión y el terreno

    // Parámetros de la proyección en perspectiva (fijos salvo aspect).
    float fovy_ = glm::radians(45.0f);   // ángulo de visión vertical (radianes)
    float near_ = 0.1f;                  // plano de recorte cercano
    float far_  = 10000.0f;              // el mundo del FDM está expresado en metros

    CameraData data_{};                  // el par view/projection ya calculado
};

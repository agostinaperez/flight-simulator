// la información mínima que un dibujador necesita para pintar UNA pieza: QUÉ malla, DÓNDE (matriz de modelo YA compuesta) y con QUÉ material
// lo produce Aircraft::collect y lo consume el loop de dibujo del main. Mantiene el "contrato" entre el
// modelo (que sabe qué piezas tiene el avión) y el dibujo (que NO debe saber cuántas piezas hay ni cómo están armadas).
#pragma once     
#include <glm/glm.hpp>  

#include "Material.h"  

class Mesh;                           // para tener un PUNTERO no hace falta el cuerpo de Mesh
class Texture;                        //idem

struct RenderItem {
    const Mesh* mesh = nullptr;        // malla a dibujar. Es un puntero a la malla de Aircraft, no una copia
    glm::mat4 model = glm::mat4(1.0f); // modelo -> mundo, YA compuesta
    Material material;                 // el material (kd, ka, ks, ns)
    const Texture* texture = nullptr;  // textura opcional (nullptr = color plano)
};
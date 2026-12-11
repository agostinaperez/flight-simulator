#pragma once  

#include <vector>     
#include <glm/glm.hpp>

#include "Mesh.h"                     // los Mesh propios (las piezas en GPU)
#include "Material.h"                 // el material de cada pieza (kd/ks/ns)
#include "RenderItem.h"               // el "contrato" de salida hacia el main

class Aircraft {
public:
    // init: arma las piezas y sus matrices locales. Llama a los generadores de primitivas (primitives::*) y sube cada malla resultante a la GPU
    //  Calcula locales_ (UNA matriz por pieza): dónde queda cada pieza dentro del sistema de referencia del modelo. Son FIJAS mientras el avión no cambie de forma
    void init();

    //recibe la orientación YA COMPUESTA. La usa el FDM: la actitud llega como ángulos (φ, θ, ψ) que el flight data convierte a una matriz.
    //   pos          : la posición del CDG en el mundo
    //   orientacion  : matriz de rotación modelo -> mundo, ya calculada
    //   escala_modelo: unidades de mundo por unidad del modelo normalizado.
    // La pose queda: M_pose = T(pos) · orientacion · S(escala) · T(-ref). -> mueve el modelo para q el cdg quede en el origen, lo escala
    //y rota alrededor de ese pujnto, lo traslada al pos recibido
    // La escala se aplica entre la orientación y la traslación del punto de referencia.
    void set_pose(glm::vec3 pos, const glm::mat4& orientacion, float escala_modelo = 1.0f);

    // agrega al vector `items` UN RenderItem por pieza, con su transformación ya compuesta (model = pose * local). Canal desalida del modelo hacia el dibujo
    void collect(std::vector<RenderItem>& items) const;

private:
    //   datos    : la malla recién generada (se la mueve), lista para subir a GPU.
    //   local    : la matriz local de ESTA pieza (fija desde init()).
    void agregar_pieza(MeshData&& datos, const glm::mat4& local, const Material& material);

    // Las tres listas van PARALELAS: el elemento i de cada una es la misma pieza.
    std::vector<Mesh>      piezas_;    // las mallas en la GPU, UNA por pieza
    std::vector<glm::mat4> locales_;   // UNA matriz local por pieza (fijas)
    std::vector<Material>  materiales_;// UN material por pieza (paralelo a piezas_)
    glm::mat4 pose_ {1.0f};           
};
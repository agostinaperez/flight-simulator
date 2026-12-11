// Todas las medidas son RELATIVAS al largo del fuselaje (L = 1)
// SISTEMA DE REFERENCIA DEL MODELO: origen en la nariz, +x ala derecha, +y arriba, +z de la nariz a la cola

// NOTA SOBRE LAS NORMALES Y EL ESCALADO:
//   * Las placas (alas, empenajes) se generan con cube(escala): el escalado NO
//     uniforme queda DENTRO del generador, por lo que las normales que produce
//     ya son perpendiculares a la forma final. En la matriz local NO se escala
//     ninguna pieza.
//   * Nunca se usa un escalado NEGATIVO (glm::scale con un -1): invierte el
//     ordenamiento de los vértices (winding) y voltea las caras. Las piezas
//     simétricas se duplican por TRASLACIÓN a la posición de enfrente.

#include "Aircraft.h"

#include <glm/gtc/matrix_transform.hpp>
#include <cmath>                        
#include <iostream>           
#include "Primitives.h"    
namespace { // Valores en un namespace sin nombre como pa q solo se vean en de este archivo


// Ejes del sistema de referencia del modelo
const glm::vec3 kEjeX(1.0f, 0.0f, 0.0f);  // lateral (alas) -> eje de CABECEO
const glm::vec3 kEjeY(0.0f, 1.0f, 0.0f);  // vertical      -> eje de GUIÑADA
const glm::vec3 kEjeZ(0.0f, 0.0f, 1.0f);  // nariz->cola   -> eje de ROLIDO

// Fuselaje (cilindro acostado)
constexpr float kRadioFuselaje = 0.08f;   // radio del "tubo" (muy esbelto)
constexpr unsigned int kGajos = 24U;      // discretización polar (redondez)
constexpr float kZFuselaje = 0.5f;        // centro del tubo en Z (nariz en z=0)

// Tapa circular del extremo trasero del fuselaje (pq la tapa de adelante no me hace falta pq pongo el cono ahí, y el cilindro es sin tapa)
MeshData tapa_trasera_fuselaje() {
    MeshData m;
    Vertex centro;
    centro.position = glm::vec3(0.0f, -0.5f, 0.0f);
    centro.normal = glm::vec3(0.0f, -1.0f, 0.0f);
    centro.tex_coords = glm::vec2(0.5f, 0.5f);
    m.vertices.push_back(centro);

    for (unsigned int i = 0; i < kGajos; ++i) {
        const float theta = static_cast<float>(2.0 * 3.14159265358979323846 * i / kGajos);
        Vertex v;
        v.position = glm::vec3(kRadioFuselaje * std::cos(theta), -0.5f,
                               kRadioFuselaje * std::sin(theta));
        v.normal = glm::vec3(0.0f, -1.0f, 0.0f);
        v.tex_coords = glm::vec2(0.5f + 0.5f * std::cos(theta),
                                 0.5f + 0.5f * std::sin(theta));
        m.vertices.push_back(v);
    }
    for (unsigned int i = 0; i < kGajos; ++i) {
        const unsigned int actual = i + 1U;
        const unsigned int siguiente = (i + 1U) % kGajos + 1U;
        m.indices.insert(m.indices.end(), {0U, actual, siguiente});
    }
    return m;
}

//Nariz (cono)
constexpr float kAnguloNariz = 40.0f;     // ángulo de conicidad α en grados, define cuánto mide la nariz hacia  adelante (H = radio / tan(α/2)).

//Alas (una placa reusada en las dos alas)
constexpr float kEnvergaduraAla = 1.0f;   // ancho total de la placa en X
                                          // (media envergadura = 0.5 por lado)
constexpr float kGrosorAla    = 0.02f;    // espesor de la placa en Y
constexpr float kCuerdaAla    = 0.30f;    // largo nariz-cola de la placa en Z
constexpr float kXAla         = 0.60f;    // centro X (la raíz queda en x=0.1,
                                          // apenas fuera del tubo del fuselaje)
constexpr float kZAla         = 0.50f;    // centro Z (sobre el medio del avión)

// Empenaje HORIZONTAL (cola, reusado en dos mitades)
constexpr float kEnvergaduraHor = 0.44f;  // ancho total de la placa en X
constexpr float kGrosorHor     = 0.015f;  // espesor
constexpr float kCuerdaHor     = 0.12f;   // cuerda en Z
constexpr float kXHor          = 0.27f;   // centro X (la raíz en x=0.05)
constexpr float kZHor          = 0.96f;   // contra la cola del tubo

// Empenaje VERTICAL (timón) 
constexpr float kGrosorVer = 0.015f;      // espesor de la placa en X
constexpr float kAltoVer   = 0.22f;      // alto de la placa en Y
constexpr float kCuerdaVer = 0.15f;      // cuerda en Z
constexpr float kYVer      = 0.11f;      // centro Y (el borde inferior en y=0)
constexpr float kZVer      = 0.96f;      // contra la cola

//Punto de referencia de la pose
const glm::vec3 kPuntoReferencia(0.0f, 0.0f, 0.40f);

// Materiales: kd y ka parten del color de la pieza; ks y ns controlan el brillo.
const Material kMaterialFuselaje{ glm::vec3(0.78f, 0.80f, 0.82f), glm::vec3(0.78f, 0.80f, 0.82f), glm::vec3(0.4f), 32.0f };  // aluminio
const Material kMaterialNariz   { glm::vec3(0.82f, 0.20f, 0.16f), glm::vec3(0.82f, 0.20f, 0.16f), glm::vec3(0.3f), 16.0f };  // rojo
const Material kMaterialAla     { glm::vec3(0.88f, 0.89f, 0.90f), glm::vec3(0.88f, 0.89f, 0.90f), glm::vec3(0.0f), 1.0f  };  // blanco
const Material kMaterialHor     { glm::vec3(0.15f, 0.35f, 0.70f), glm::vec3(0.15f, 0.35f, 0.70f), glm::vec3(0.0f), 1.0f  };  // azul
const Material kMaterialVer     { glm::vec3(0.88f, 0.89f, 0.90f), glm::vec3(0.88f, 0.89f, 0.90f), glm::vec3(0.0f), 1.0f  };  // blanco

} 

void Aircraft::init() {
    piezas_.clear();
    locales_.clear();
    materiales_.clear();

    // El cilindro acostado del generador nace con el eje en Y. Para acostarlo hay que girarlo -90° alrededor de X
    //Como es un cilindro SIN tapas, el sentido no se nota. El tubo queda centrado en
    // z=0.5: la nariz del tubo en z=0 (coincide con el origen del modelo) y la cola en z=1
    glm::mat4 local = glm::mat4(1.0f);               
    local = glm::translate(local, glm::vec3(0.0f, 0.0f, kZFuselaje));
    local = glm::rotate(local, glm::radians(-90.0f), kEjeX);
    agregar_pieza(primitives::cylinder(kRadioFuselaje, 1.0f, kGajos), local, kMaterialFuselaje);

    agregar_pieza(tapa_trasera_fuselaje(), local, kMaterialFuselaje);

    // La altura de la nariz la deduce el generador del semiángulo H = radio / tan(α/2). El cono nace con el ápice en +Y
    //Traslado el cono -H/2 en Z para que su base  quede en z=0, encastrado en la nariz del fuselaje; el ápice
    // queda en z = -H, adelante de todo
    const float hNariz = kRadioFuselaje / std::tan(glm::radians(kAnguloNariz) * 0.5f);
    local = glm::mat4(1.0f);
    local = glm::translate(local, glm::vec3(0.0f, 0.0f, -hNariz * 0.5f));
    local = glm::rotate(local, glm::radians(-90.0f), kEjeX);
    agregar_pieza(primitives::cone(kRadioFuselaje, kAnguloNariz, kGajos), local, kMaterialNariz);

    // La malla de las alas se genera una vez, ambas son piezas con = geometría
    // y matrices locales espejadas. El espejado se hace por TRASLACIÓN al lado opuesto y NO con escala
    // negativa, que invertiría el winding de los vértices.
    MeshData datos_ala = primitives::cube(kEnvergaduraAla, kGrosorAla, kCuerdaAla);
    local = glm::mat4(1.0f);
    local = glm::translate(local, glm::vec3(kXAla, 0.0f, kZAla));   // ala derecha
    agregar_pieza(MeshData(datos_ala), local, kMaterialAla);      

    local = glm::mat4(1.0f);
    local = glm::translate(local, glm::vec3(-kXAla, 0.0f, kZAla));  // ala izquierda
    agregar_pieza(MeshData(datos_ala), local, kMaterialAla);         

    // empenaje horizontal. Misma idea que las alas
    MeshData datos_hor = primitives::cube(kEnvergaduraHor, kGrosorHor, kCuerdaHor);
    local = glm::mat4(1.0f);
    local = glm::translate(local, glm::vec3(kXHor, 0.0f, kZHor));   // mitad derecha
    agregar_pieza(MeshData(datos_hor), local, kMaterialHor);   
    local = glm::mat4(1.0f);
    local = glm::translate(local, glm::vec3(-kXHor, 0.0f, kZHor));  // mitad izquierda
    agregar_pieza(MeshData(datos_hor), local, kMaterialHor);       

    // empenaje vertical
    // Placa parada sobre la cola, el alto va en Y. Se traslada a la mitad del alto (kYVer) para que su borde inferior quede apoyado en y=0
    local = glm::mat4(1.0f);
    local = glm::translate(local, glm::vec3(0.0f, kYVer, kZVer));
    agregar_pieza(primitives::cube(kGrosorVer, kAltoVer, kCuerdaVer),local, kMaterialVer);

    // mallas DISTINTAS generadas = 5  vs piezas = 7
    std::cout << "[Aircraft] modelo armado: " << piezas_.size()
              << " piezas a partir de 5 mallas distintas\n";
}

// set_pose: rearma la pose desde una orientación ya compuesta.
void Aircraft::set_pose(glm::vec3 pos, const glm::mat4& orientacion, float escala_modelo) {
    // T(pos): el avión a su lugar del mundo.
    pose_ = glm::translate(glm::mat4(1.0f), pos);
    // La orientación del FDM (matriz modelo -> mundo ya compuesta).
    pose_ = pose_ * orientacion;
    // El modelo está dibujado en unidades normalizadas, la escala lo lleva a metros
    pose_ = glm::scale(pose_, glm::vec3(escala_modelo));
    // T(-ref): el CDG al origen, para que la rotación haya sido alrededor del punto de referencia y no del origen del modelo (la nariz).
    pose_ = pose_ * glm::translate(glm::mat4(1.0f), -kPuntoReferencia);
}

// carma la lista de RenderItem con la transformación ya compuesta.
void Aircraft::collect(std::vector<RenderItem>& items) const {
    items.clear();

    // Un item por pieza; las tres listas tienen el mismo largo y mismo orden.
    const std::size_t n = piezas_.size();
    for (std::size_t i = 0; i < n; ++i) {
        RenderItem item;                  // el item de la pieza i
        item.mesh  = &(piezas_[i]);       // presto la malla (la posee Aircraft)
        item.model = pose_ * locales_[i]; // compongo: pose * local (en ese orden)
        item.material = materiales_[i];    // su material (kd/ks/ns)
        items.push_back(item);            // lo agrego a la lista
    }
}

// agrega una pieza a las tres listas a la vez.
void Aircraft::agregar_pieza(MeshData&& datos, const glm::mat4& local, const Material& material) {
    piezas_.emplace_back();               // crea un Mesh VACÍO al final de la lista
    piezas_.back().load(datos);           // lo lleno: crea VAO/VBO/EBO y sube a GPU
    locales_.push_back(local);            // registro la matriz local de esta pieza
    materiales_.push_back(material);      // registro el material (mismo índice)
}

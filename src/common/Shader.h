// maneja el programa de shaders. Los shaders (vertex y fragment) le dicen a la GPU cómo pintar y dond

//Esta clase devuelve bool (falso si algo falló). Quien lee el disco es ResourceManager. Esta clase recibe el texto ya leído, no lee archivos, solo compila/linkea. 
//Así el módulo no depende de rutas ni del filesystem. No copiar, sí mover, clear() etc igual q mesh
// hay DOS versiones de cada setter de uniforms, por nombre y x ubicacion.

#pragma once     
#include <glm/glm.hpp>              
#include <string>                    
#include <vector>               

class Shader {
public:
    Shader() = default;

    ~Shader();

    // const Shader& referencia a un shader existente, const Shader&& referencia a un shader que se va a mover
    
    // Copiar prohibido: DOS dueños del mismo programa = doble borrado.
    Shader(const Shader&) = delete;                                  // copia, borrada
    Shader& operator=(const Shader&) = delete;                       // copia, borrada

    // Mover permitido: transfiere el nombre del programa y deja al origen en cero.
    Shader(Shader&& other) noexcept;                                 // move ctor
    Shader& operator=(Shader&& other) noexcept;                      // move asign

    // Compila vertex + fragment y libera los objetos intermedios. No abre archivos.
    // fs_parts se concatena en orden; su primera fuente debe ser "#version ...".
    bool compile_from_sources(const std::string& vs, const std::vector<std::string>& fs_parts);

    // activa el programa para dibujar (glUseProgram) antes de dibujar
    void use(void) const;

    // consulta UNA VEZ la ubicación (número) de un uniform por su nombre
    int loc(const std::string& nombre) const;

    // fija una matriz 4x4 en el programa. GLSL la espera por COLUMNAS (como glm la guarda).
    void set_uniform(int ubicacion, const glm::mat4& m) const;

    //fija un vector de 3 floats.
    void set_uniform(int ubicacion, const glm::vec3& v) const;

    // fija una matriz 3x3. Se usa para la matriz normal
    // transforma las normales al espacio de mundo cuando el modelo tiene escalado no uniforme.
    void set_uniform(int ubicacion, const glm::mat3& m) const;

    // fija un único valor 
    void set_uniform(int ubicacion, float valor) const;

    // set_uniform para flags corte correccion gamma
    void set_uniform(int ubicacion, bool valor) const;

    void clear(void);

private:
    unsigned int id_ {0U};            
};          
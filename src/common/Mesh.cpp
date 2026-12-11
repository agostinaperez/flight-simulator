// lo que se crea (VAO, VBO, EBO) se borra en esta misma clase, y en ningún otro lado del programa.

#include "Mesh.h"                        

#include <glad/gl.h>                   
#include <cstddef>                       // offsetof: calcula desplazamientos


// Destructor: libera lo que este objeto posee.
// Cualquier Mesh muere acá; si quedó en cero (movida o clear()), no hace nada.
Mesh::~Mesh() {
    clear();                             // borra VAO/VBO/EBO si existen
}                                        

// load: sube la malla a la GPU y arma el VAO, el VBO y el EBO.
// Llamarla dos veces libera lo anterior y vuelve a armar todo.
void Mesh::load(const MeshData& data) {
    // Si no hay vértices o no hay índices, no hay nada que subir 
    if (data.vertices.empty() || data.indices.empty()) {  
        count_ = 0;                                        
        return;                                            
    }                                                      

    clear(); 

    // Crear y subir el VBO (bytes de los vértices) 
    glCreateBuffers(1, &vbo_);           // pido 1 nombre de buffer nuevo a la GPU
    // Subo TODA la lista a VRAM con glNamedBufferData:
    //   - tamaño = vértices * bytes que ocupa cada Vertex (el buffer entrelazado)
    //   - datos  = puntero al comienzo de la lista (std::vector es contigua)
    //   - GL_STATIC_DRAW =le digo al driver q se escribe una vez, se dibuja mucho
    glNamedBufferData(vbo_,                                               // target
                      data.vertices.size() * sizeof(Vertex),             // bytes
                      data.vertices.data(),                              // datos RAM
                      GL_STATIC_DRAW);                                   // uso

    // Crear y subir el EBO (bytes de los índices) -
    glCreateBuffers(1, &ebo_);           //los índices
    glNamedBufferData(ebo_, data.indices.size() * sizeof(unsigned int), data.indices.data(), GL_STATIC_DRAW);

    // Crear el VAO
    glCreateVertexArrays(1, &vao_);      // pido 1 nombre de VAO a la GPU

    // Ranura de datos 0 del VAO: enchufo el VBO, desde el byte 0, y le digo que cada vértice empieza cada `sizeof(Vertex)` bytes (32) → el stride.
    glVertexArrayVertexBuffer(vao_,      // en qué VAO
                              0,         // ranura (binding) 0               [data]
                              vbo_,      // qué buffer usar                  [VBO]
                              0,         // offset del primer vértice        [0]
                              sizeof(Vertex));   // stride: bytes por vértice [32]

    // Ranura DEDICADA de EBO del VAO: conecto el buffer de índices al VAO.
    // Hacer esto acá es lo que permite que glDrawElements sepa de dónde sale c índice SIN tener que bindear el EBO en cada frame
    glVertexArrayElementBuffer(vao_, ebo_);

    // Definir los atributos con una lista de descriptores 
    // Cada entrada dice: qué location del shader, cuántos floats, y en qué byte dentro del Vertex empieza. Los offsets se CALCULAN con offsetof()
    // si Vertex cambia, el número se actualiza solo.
    struct AttribSpec {                  // descripción local de un atributo
        unsigned int location;           //   "location" (0, 1 o 2) del shader
        unsigned int componentes;        //   cuántos floats lee
        std::size_t  offset;             //   desplazamiento en bytes dentro de Vertex
    };                                  

    const AttribSpec specs[] = {         // se lee una vez por atributo
        {0U, 3U, offsetof(Vertex, position)},    // 0 = posición:  3 floats (x,y,z)
        {1U, 3U, offsetof(Vertex, normal)},      // 1 = normal:    3 floats (nx,ny,nz)
        {2U, 2U, offsetof(Vertex, tex_coords)},  // 2 = textura:   2 floats (u,v)
    };                           

    for (const AttribSpec& s : specs) { 
        glVertexArrayAttribFormat(vao_,               // en qué VAO
                                  s.location,         // atributo N
                                  static_cast<int>(s.componentes),  // 3 floats
                                  GL_FLOAT,           // tipo de cada componente
                                  GL_FALSE,           // no normalizo
                                  static_cast<unsigned int>(s.offset));  // byte inicial

        // el atributo N lee desde la ranura de datos 0 (donde enchufé el VBO)
        glVertexArrayAttribBinding(vao_, s.location, 0);
        // Prender el atributo. Si no, la GPU lo ignora y todo sale negro
        glEnableVertexArrayAttrib(vao_, s.location);
    }                                    

    // Guardar cuántos índices hay que dibujar
    count_ = static_cast<int>(data.indices.size());
}       

void Mesh::clear(void) {
    if (vao_ != 0U) {                
        glDeleteVertexArrays(1, &vao_); // libero el VAO en la GPU
        vao_ = 0U;                     // el nombre vuelve a cero 
    } 
    if (vbo_ != 0U) {                 
        glDeleteBuffers(1, &vbo_);    
        vbo_ = 0U;                    
    }                                 
    if (ebo_ != 0U) {                 
        glDeleteBuffers(1, &ebo_);    
        ebo_ = 0U;                    
    }                                  
    count_ = 0;                        
}                                     


// Movimiento: el nuevo dueño se lleva los nombres y el viejo queda en cero.

Mesh::Mesh(Mesh&& other) noexcept                 // constructor de movimiento
: vao_(other.vao_),               // copio el nombre del VAO (el nuevo dueño)
      vbo_(other.vbo_),               // copio el nombre del VBO
      ebo_(other.ebo_),               // copio el nombre del EBO
      count_(other.count_) {          // copio la cantidad de índices
    // El objeto de origen ya no posee así qse pone en cero para que su destructor no libere algo que ahora es del nuevo dueño
    other.vao_  = 0U;    
    other.vbo_  = 0U;  
    other.ebo_  = 0U; 
    other.count_ = 0;
}              


// Asignación por movimiento: libero lo que YA poseía, luego me quedo con lo del origen y el origen queda en cero.

Mesh& Mesh::operator=(Mesh&& other) noexcept {
    if (this != &other) {             // el objeto no se mueve a sí mismo (undefined si lo hago)
        clear(); 
        vao_  = other.vao_; 
        vbo_  = other.vbo_;
        ebo_  = other.ebo_; 
        count_ = other.count_;
        other.vao_ = other.vbo_ = other.ebo_ = 0U;   // el origen queda en cero
        other.count_ = 0;
    } 
    return *this;                     // devuelve la referencia a sí mismo
}
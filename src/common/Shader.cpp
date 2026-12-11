#include "Shader.h" 

#include <glad/gl.h> 
#include <iostream>

namespace {                             

std::string log_shader(GLuint shader) { 
    GLint largo = 0;                     // variable que recibe el largo
    // Pido la longitud del log. GL_INFO_LOG_LENGTH INCLUYE el carácter '\0'
    // final de la string C, por eso después resto 1 para el std::string.
    glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &largo);
    if (largo <= 1) {                    // 0 o 1 es q no hay texto de log
        return std::string();            
    }  
    // Reservo un string del tamaño justo (largo - 1, menos el '\0' final).
    std::string texto(static_cast<std::size_t>(largo) - 1, '\0');
    // GL llena el buffer con el log. text.data() = puntero al interior del string.
    glGetShaderInfoLog(shader, largo, nullptr, texto.data());
    return texto;                      
}                                       

// igual pero para el log de linkeado de un programa completo.
std::string log_program(GLuint program) { 
    GLint largo = 0; 
    glGetProgramiv(program, GL_INFO_LOG_LENGTH, &largo);
    if (largo <= 1) {                   
        return std::string(); 
    }                                
    std::string texto(static_cast<std::size_t>(largo) - 1, '\0'); 
    glGetProgramInfoLog(program, largo, nullptr, texto.data());  
    return texto;                      
}                                    

// compila un shader (vertex o fragment) a partir de variasfuentes. glShaderSource recibe un arreglo de cadenas y las concatena como un
// único texto. Devuelve true y guarda el shader si compiló
bool compilar_etapa(GLenum tipo, const std::vector<std::string>& fuentes,
                    GLuint& shader, const char* nombre) {
    shader = glCreateShader(tipo);              // pido 1 objeto shader a la GPU

    // Convierto los std::string a un arreglo de const char* (lo que espera GL)
    std::vector<const char*> punteros;
    punteros.reserve(fuentes.size());
    for (const std::string& f : fuentes) {
        punteros.push_back(f.c_str());
    }
    glShaderSource(shader, static_cast<GLsizei>(punteros.size()),
                   punteros.data(), nullptr);   // la paso a opengl las fuentes (concatenadas) pq tengo la version, el codigo, etc
    glCompileShader(shader);                    // la GPU compila el texto

    GLint ok = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (ok == GL_FALSE) {                       // no compiló
        std::cout << "[Shader] ERROR compilando " << nombre << " shader:\n"
                  << log_shader(shader) << "\n";        // imprimo el log del driver
        glDeleteShader(shader);                 // libero el objeto roto
        shader = 0;
        return false;
    }
    return true;
}

} 

Shader::~Shader() {
    clear();                           
}                       

// el fragment shader se arma concatenando varias fuentes
bool Shader::compile_from_sources(const std::string& vs, const std::vector<std::string>& fs_parts) {
    clear();

    // vertex shader (1 sola fuente)
    GLuint v = 0;
    if (!compilar_etapa(GL_VERTEX_SHADER, {vs}, v, "VERTEX")) {
        return false;                           // el log ya se imprimió
    }

    // fragment shader (varias fuentes)
    GLuint f = 0;
    if (!compilar_etapa(GL_FRAGMENT_SHADER, fs_parts, f, "FRAGMENT")) {
        glDeleteShader(v);                      // libero el vertex ya compilado si es q esta compilación falló
        return false;
    }

    GLuint prog = glCreateProgram();            // pido un programa nuevo
    glAttachShader(prog, v);                    // agarro el vertex compilado
    glAttachShader(prog, f);                    // agarro el fragment compilado
    glLinkProgram(prog);                        // los uno en un binario final

    GLint ok_l = 0;                             // resultado del linkeo
    glGetProgramiv(prog, GL_LINK_STATUS, &ok_l);
    if (ok_l == GL_FALSE) {                     // no linkeó
        std::cout << "[Shader] ERROR linkeando programa:\n"
                  << log_program(prog) << "\n";
        glDeleteProgram(prog);
        glDeleteShader(v);
        glDeleteShader(f);
        return false;
    }

    // Los shaders sueltos ya están "fusionados" en el programa; se borran y el programa sigue válido (la GPU conserva el binario linkeado internamente)
    glDeleteShader(v);
    glDeleteShader(f);
    id_ = prog;                                 // ahora poseo el programa
    return true;
}
// activa el programa para los dibujos siguientes.
void Shader::use(void) const {
    glUseProgram(id_);                              // el driver marca "prog actual"
}                                                   // (id_ == 0 sería no usar programa)

// pide al driver el número de ubicación del uniform por su nombre.
// Se llama UNA vez (cuando se arma la escena) y el loop reutiliza ese int.
int Shader::loc(const std::string& nombre) const {
    // glGetUniformLocation busca el uniform dentro del PROGRAMA linkeado y
    // devuelve su índice (la "dirección" donde está). -1 = no existe/no se usa.
    return glGetUniformLocation(id_, nombre.c_str());
}

// La técnica DSA: glProgramUniform* escribe en el programa SIN bindearlo
// (no hace falta glUseProgram antes). La versión por ubicación hace la misma  llamada pero sin volver a pedir el índice por texto.
void Shader::set_uniform(int ubicacion, const glm::mat4& m) const {
    // matrix4fv: fija una mat4. GL_FALSE = NO trasponga (glm ya está en el
    // orden de columnas que espera GLSL). &m[0][0] = inicio de los 16 floats.
    glProgramUniformMatrix4fv(id_, ubicacion, 1, GL_FALSE, &m[0][0]);
}

void Shader::set_uniform(int ubicacion, const glm::vec3& v) const {
    // 3fv: fija un vec3 (tres floats). &v.x = primer float del vector.
    glProgramUniform3fv(id_, ubicacion, 1, &v.x);
}

void Shader::set_uniform(int ubicacion, const glm::mat3& m) const {
    // Matrix3fv: fija una mat3 (la matriz normal). GL_FALSE = no trasponga (glm
    // ya está en el orden de columnas que espera GLSL).
    glProgramUniformMatrix3fv(id_, ubicacion, 1, GL_FALSE, &m[0][0]);
}

void Shader::set_uniform(int ubicacion, float valor) const {
    // 1f: fija un solo float. Las otras son ...2fv/...4fv para vec2/vec4.
    glProgramUniform1f(id_, ubicacion, valor);
}

void Shader::set_uniform(int ubicacion, bool valor) const {
    // 1i: un bool se pasa como int (0/1) al uniform bool del shader.
    glProgramUniform1i(id_, ubicacion, valor ? 1 : 0);
}

void Shader::clear(void) {
    if (id_ != 0U) {                               
        glDeleteProgram(id_);                    
        id_ = 0U;                                  
    }                                         
}                                                   

// movimiento, el nuevo dueño se lleva el programa y el origen queda en cero.
Shader::Shader(Shader&& other) noexcept             
    : id_(other.id_) {                              // me quedo con el nombre del programa
    other.id_ = 0U;                                 // el origen deja de poseerlo
}                                                   

// Asignación por movimiento: libero lo que tenía, me quedo con lo del origen.
Shader& Shader::operator=(Shader&& other) noexcept {   
    if (this != &other) {                           
        clear();                                    
        id_ = other.id_;                            
        other.id_ = 0U;                             
    }                                               
    return *this;                                   
}                                                   
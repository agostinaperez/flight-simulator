#include "ResourceManager.h"

#include <cstddef>
#include <fstream>                 
#include <sstream>                
#include <stdexcept>               
#include <string>       
#include <filesystem>  
#include <utility>  

//  compila la IMPLEMENTACIÓN de stb_image acá(un solo .cpp de todo el proyecto). Si se definiera en más de un .cpp, el linkeador
// daría error de símbolos duplicados. La decodificación de imágenes es tarea del CPU, OpenGL no interviene (solo procesa los bytes ya decodificados).
#define STB_IMAGE_IMPLEMENTATION
#include <stb/stb_image.h>
// assets_root : carpeta base de los recursos. Ahí se resuelven las rutas que se piden relativas (ej. "shaders/basic.vs").
ResourceManager::ResourceManager(const std::filesystem::path& assets_root)
    : assets_root_(assets_root)     // inicializa el miembro con la raíz recibida
{                                   // el cache (shaders_sources_) empieza vacío
}

const ShaderSource& ResourceManager::load_shader_source(const std::string& key, const std::string& vs_file, const std::string& fs_file) {
    if (key.empty()) {                      
        throw std::invalid_argument(     
            "[ResourceManager] load_shader_source: la clave no puede ser vacía.");
    }                                        

    // La clave está en el cache?
    const auto it = shaders_sources_.find(key); // it = iterador a la entrada si existe, o end() si la clave NO está cargada
    if (it != shaders_sources_.end()) {         
        const LoadedShader& cached = it->second; // referencia a la entrada guardada (o sea el segundo valor, el first sería la clave)
        // Corroboro que los archivos pedidos sean los mismos que ya guardé.
        // Si coinciden es cache hit: devuelvo lo existente, NO vuelvo a leer disco.
        const bool mismo_archivo = cached.vs_file == vs_file && cached.fs_file == fs_file;
        if (mismo_archivo) {                  
            return cached.source;               
        }    
        // Si los archivos difieren ES UN ERROR.
        throw std::runtime_error("[ResourceManager] La clave '" + key + "' ya está cargada con OTROS archivos " +  "(guardado: vs='"+  cached.vs_file + "' fs='" +    // lo que había...
            cached.fs_file + "'; pedido: vs='" + vs_file + "' fs='" + fs_file + "'). " +"Usá otra clave.");
    }     

    //en la primer carga leo todo y lo guardo en el cache 
    ShaderSource src;                           // struct temporal con el texto nuevo
    src.vs = read_shader_file(vs_file, "VS");   // lee el vertex desde el disco
    src.fs = read_shader_file(fs_file, "FS");   // lee el fragment desde el disco
    LoadedShader nueva_entrada = {              
        src,                                    //   los textos leídos
        vs_file,                                //   rutas originales
        fs_file                                 
    };                                     

    // Inserto la entrada en el mapa. `insert` NO pisa claves existentes y me devuelve un par {iterador, bool}: bool=true si la inserción fue exitosa.
    const auto [out, insertado] = shaders_sources_.insert({key, nueva_entrada});  // clave -> entrada

    if (!insertado) {                          
        throw std::logic_error("[ResourceManager] No se pudo insertar '" + key + "' en el cache.");
    }                                          

    return out->second.source; // devuelvo la referencia ya cacheadada (apunta adentro del mapa)
}  


// lee un archivo del disco y devuelve su contenido en texto.
std::string ResourceManager::read_shader_file(const std::string& shader_file, const std::string& shader_type) const {
    if (shader_file.empty()) {                  // VS/FS siempre deben traer archivo
        throw std::invalid_argument("[ResourceManager] " + shader_type + ": no se indicó el nombre del archivo.");
    } 

    // Resolver la ruta completa 
    std::filesystem::path ruta(shader_file);    
    if (!ruta.is_absolute()) {                  
        ruta = assets_root_ / ruta;             
    }                                           

    if (!std::filesystem::exists(ruta)) {       // ¿existe la ruta? (archivo o carpeta)
        throw std::runtime_error("[ResourceManager] " + shader_type + ": no existe el archivo '" + shader_file +"' (busqué en: " + ruta.string() + ").");
    }                                          
    if (!std::filesystem::is_regular_file(ruta)) {  // ¿es un archivo normal? 
        throw std::runtime_error("[ResourceManager] " + shader_type + ": la ruta '" + ruta.string() + "' no es un archivo regular (¿es una carpeta?).");
    }  
    //Abrir y leer el contenido 
    // ios::binary: modo binario. No hace traducciones de fin de línea, así el textoq se lee es el mimso
    std::ifstream in(ruta, std::ios::binary);   
    if (!in.is_open()) {                       
        throw std::runtime_error("[ResourceManager] " + shader_type + ": no pude abrir '" + ruta.string() + "'.");
    } 

    std::ostringstream buffer;                  // acumulador de texto
    buffer << in.rdbuf();                       // tiro todo el archivo al buffer
    if (in.bad()) {                         
        throw std::runtime_error("[ResourceManager] " + shader_type + ": error de lectura al leer '" + ruta.string() + "'.");
    } 

    return buffer.str();                       
}    

//decodifica una imagen (stb_image) y la cachea como RGBA
const ImageData& ResourceManager::load_image(const std::string& key, const std::string& file, bool flip_vertically) {
    if (key.empty()) {
        throw std::invalid_argument("[ResourceManager] load_image: la clave no puede ser vacía.");
    }
    const auto it = images_.find(key); //ya está en cache?
    if (it != images_.end()) {
        // Cache hit solo si el archivo y la inversión coinciden. Si la MISMA
        // imagen se pide una vez invertida y otra no (o desde otro archivo) es
        // un error, igual que con los shaders: la clave identifica UNA imagen.
        if (it->second.file == file && it->second.flip_vertically == flip_vertically) {
            return it->second.data;
        }
        throw std::runtime_error("[ResourceManager] La clave '" + key +
            "' ya está cargada con otra imagen (o con otro flip). Usá otra clave.");
    }

    // Resolver la ruta completa
    std::filesystem::path ruta(file);
    if (!ruta.is_absolute()) {
        ruta = assets_root_ / ruta;
    }

    // Decodificar. El último argumento (4) fuerza RGBA 
    // El flip es un estado global de stb_image: se fija justo antes de cargar  y se restaura a 0 al terminar, para no contaminar la siguiente carga.
    stbi_set_flip_vertically_on_load(flip_vertically ? 1 : 0);
    int w = 0, h = 0, canales = 0;
    unsigned char* datos = stbi_load(ruta.string().c_str(), &w, &h, &canales, 4);
    stbi_set_flip_vertically_on_load(0);

    if (datos == nullptr) {
        throw std::runtime_error("[ResourceManager] load_image: no se pudo decodificar '" +
            file + "': " + stbi_failure_reason());
    }

    // Copiar los bytes a un vector propio (RAII, adquisicion de recursos mediante inicializacion) y liberar el buffer de stb
    //en este caso los pixels administran automaticamente su memoria al ser inicializados y al dejar de usarse su destructor libera esa memoria
    ImageData img;
    img.width    = w;
    img.height   = h;
    img.pixels.assign(datos, datos + static_cast<std::size_t>(w) * h * 4);
    stbi_image_free(datos); //datos no es RAII por eso tengo q liberar manualmente la memoria

    // Guardar en el cache
    const auto [out, insertado] = images_.insert({key, {img, file, flip_vertically}});
    if (!insertado) {
        throw std::logic_error("[ResourceManager] No se pudo insertar '" + key + "' en el cache de imágenes.");
    }
    return out->second.data;
}

// archivo de TEXTO genérico
const std::string& ResourceManager::load_text(const std::string& key, const std::string& file) {
    if (key.empty()) {
        throw std::invalid_argument("[ResourceManager] load_text: la clave no puede ser vacía.");
    }
    const auto it = texts_.find(key);
    if (it != texts_.end()) {
        return it->second;
    }
    std::string texto = read_shader_file(file, "TEXT");
    const auto [out, insertado] = texts_.insert({key, std::move(texto)});
    if (!insertado) {
        throw std::logic_error("[ResourceManager] No se pudo insertar '" + key + "' en el cache de texto.");
    }
    return out->second;
}

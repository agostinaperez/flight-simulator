// Este módulo lee los shaders del disco como archivos externos (.vs / .fs), mantiene una copia en memoria (cache) y la deja
// disponible para el resto del proyecto.
// El shader se referencia x nombre semántico sin repetir rutas de archivo. Mover o renombrar el archivo en disco no obliga a tocar el código
// y el mimso archivo se puede cargar 2 veces c claves distintas.
// devuelve una REFERENCIA const: no se copian los textos de los shaders. La referencia es válida mientras viva el ResourceManager.

#pragma once  
#include <string>                 
#include <filesystem>     
#include <unordered_map>        
#include <vector>              

// el código fuente de un programa de shader.
struct ShaderSource {            
    std::string vs;                // código fuente del vertex shader
    std::string fs;                // código fuente del fragment shader
};                              

// una imagen YA DECODIFICADA del lado del CPU. La decodificación es tarea del CPU (stb_image); la textura es
// un recurso de GPU que se administra en otro módulo (Texture)
struct ImageData {
    int width    = 0;             // ancho en píxeles
    int height   = 0;             // alto en píxeles
    // Los píxeles se guardan SIEMPRE como RGBA (4 bytes por texel).
    std::vector<unsigned char> pixels;
};

// administra los recursos del proyecto en memoria cache
// Instanciar uno con la carpeta raíz de los assets; todas las rutas de los archivos de shader se resuelven relativas a esa raíz
class ResourceManager {
public:
    // guarda la raíz de assets y deja el cache vacío.
    // Se marca explicit para que no se pueda hacer una conversión implícita
    explicit ResourceManager(const std::filesystem::path& assets_root);

    
    // lee del disco (solo la primera vez) y guarda en cache.
    //   key     : clave (nombre lógico) con la que el resto del código pide este shader. Ej. "triangulo".
    //   vs_file : archivo del vertex shader, relativo a assets_root_.
    //   fs_file : archivo del fragment shader, relativo a assets_root_.
    // Devuelve una REFERENCIA const a la entrada del cache
    const ShaderSource& load_shader_source(const std::string& key, const std::string& vs_file, const std::string& fs_file);

    // decodifica una imagen del disco (stb_image) y la guarda en el cache como RGBA
    //   key             : clave con la que se pide la imagen después.
    //   file            : archivo, relativo a assets_root_.
    //   flip_vertically : si true, se invierte verticalmente al cargar (lo que necesita una textura 2D por la convención de OpenGL:
    //                     origen abajo-izquierda). Las caras de un cubemap NO se
    //                     invierten (convención RenderMan, origen arriba-izquierda).
    const ImageData& load_image(const std::string& key, const std::string& file, bool flip_vertically);

    // lee un archivo de TEXTO cualquiera (ej. un .glsl de código común) y lo cachea
    const std::string& load_text(const std::string& key, const std::string& file);

private:
    // ENTRADA interna del cache. Además del texto leído guarda las rutas originales. Así, cuando se repite una clave, el módulo puede
    // comparar los archivos pedidos contra los ya guardados y detectar el conflicto de la decisión 
    
    struct LoadedShader {         
        ShaderSource source;       // el texto ya leído (vs/fs)
        std::string vs_file;       // archivo original del vertex (para comparar)
        std::string fs_file;       // archivo original del fragment (para comparar)
    };                           

    
    // lee UN archivo de shader del disco y devuelve su texto.
    //   shader_file : ruta del archivo (absoluta o relativa a assets_root_)
    //   shader_type : etiqueta de diagnóstico ("VS" o "FS") para que el mensaje de error diga qué etapa falló exactamente.
    std::string read_shader_file(const std::string& shader_file,
                                 const std::string& shader_type) const;

    // además de los datos decodificados guarda el archivo y el flag de inversión para detectar conflictos de clave
    struct ImageEntry {
        ImageData   data;
        std::string file;
        bool        flip_vertically = false;
    };

    std::filesystem::path assets_root_;          // raíz donde viven los assets
    std::unordered_map<std::string, LoadedShader> shaders_sources_;  // el cache de shaders
    std::unordered_map<std::string, ImageEntry>  images_;            // el cache de imágenes
    std::unordered_map<std::string, std::string> texts_;             // el cache de texto
};
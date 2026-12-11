// Las texturas se trabajan igual que los buffers: hay que reservar espacio en
// memoria de GPU y, al terminar, liberarlo. Por eso siguen las mismas reglas de propiedad que Mesh:
// copiar no se puede, mover sí!! Esta clase NO DECODIFICA LA IMAGEN!!! A eso lo hace el CPU, el resourcemanager
//esta clase lo q recibe es un imagedata ya decodificado y sube los bytes a la gpu. Como Meshdata (datos) y Mesh (gpu)
//la imagen se invierte en la carga (el resourcemanagaer). siempre y cuando sea necesario obvio
//la textura puede ser 2d o cubemap
#pragma once   

#include <array>            
#include <stdexcept> 

#include "ResourceManager.h"      

class Texture {
public:
    Texture() = default;

    ~Texture();

    Texture(const Texture&) = delete;
    Texture& operator=(const Texture&) = delete;
    Texture(Texture&& other) noexcept;
    Texture& operator=(Texture&& other) noexcept;

    // load_2d: sube una textura 2D desde una imagen ya decodificada.
    // Las 4 etapas (crear, reservar, llenar, parametrizar) con DSA. Reserva los
    // niveles de mipmap (1 + floor(log2(max(w,h)))) y los genera con
    // glGenerateTextureMipmap.
    void load_2d(const ImageData& image);

    // load_cubemap: sube las 6 caras en el orden +X -X +Y -Y +Z -Z. Las caras llegan
    // SIN invertir (al revés que una 2D). Almacenamiento GL_RGB8
    // (los datos RGBA se convierten) y GL_CLAMP_TO_EDGE en las 3 direcciones.
    void load_cubemap(const std::array<const ImageData*, 6>& faces);

    // bind: conecta la textura a una unidad de textura (0, 1, ...) para el próximo dibujo. El sampler del shader apunta a esa unidad (layout binding).
    void bind(unsigned int unit) const;

    // set_filters / set_wrap: cambian el muestreo de una textura ya creada
    // Los valores son las constantes de OpenGL (GL_LINEAR, etc.) declaradas como int para no arrastrar glad a este header.
    void set_filters(int min_filter, int mag_filter);
    void set_wrap(int wrap_s, int wrap_t, int wrap_r);

    void clear(void);

private:
    unsigned int id_ {0U};      
};

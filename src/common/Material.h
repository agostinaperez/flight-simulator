// Los nombres coinciden EXACTAMENTE con el struct `Material` del código GLSL
// común (assets/shaders/iluminacion.glsl): eso permite pasar este struct a la
// función de iluminación por uniform como `uniform Material uMaterial;` y
// direccionar cada campo con glGetUniformLocation("uMaterial.kd"), "uMaterial.ka", etc.
#pragma once            

#include <glm/glm.hpp>     

// coeficientes del modelo de Phong de una superficie.
struct Material {
    glm::vec3 kd = glm::vec3(1.0f);    // coeficiente difuso
    glm::vec3 ka = kd;                 // coeficiente ambiente (por defecto, igual a kd)
    glm::vec3 ks = glm::vec3(0.0f);    // coeficiente especular
    float ns = 1.0f;                   // exponente especular
};

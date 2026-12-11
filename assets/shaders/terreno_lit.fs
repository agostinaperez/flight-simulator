// Fragment shader del terreno iluminado

//esto pinta el terreno posta!!! wl background_lit pinta una continuación lejana y plana del terreno, si miro abajo del horizonte
//pq el terreno real no se extiende hasta el infinito pero el background si da esa impresión
in vec3 vPosMundo;
in vec3 vNormalMundo;
in vec2 vTexCoord;

layout (binding = 0) uniform sampler2D uTextura;

out vec4 FragColor;

void main()
{
    vec3 N = normalize(vNormalMundo);   //como combiné (interpolé) las normales de los vértices del triángulo, tengo q volver a hacer q sea unitario

    Material m;
    m.kd = a_lineal(texture(uTextura, vTexCoord).rgb);  // la textura está en sRGB
    m.ka = m.kd;                                        // ambiente del mismo color base
    m.ks = vec3(0.0); 
    m.ns = 1.0;

    vec3 color = iluminar(vPosMundo, N, m);     // las cuentas, en lineal
    color = aplicar_niebla(color, vPosMundo);   // uNieblaColor ya está en lineal

    FragColor = vec4(uCorreccion ? a_srgb(color) : color, 1.0);
}

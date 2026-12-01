#version 330 core
out vec4 FragColor;

struct DirLight {
    vec3 direction;
    vec3 ambient;
    vec3 diffuse;
    vec3 specular;
};

in vec2 TexCoords;
in vec4 Color;
in float UseTexture;
in vec3 Normal;
in vec3 FragPos;

uniform sampler2D texture_diffuse1;
uniform sampler2D texture_specular1;
uniform DirLight dirLight;
uniform vec3 viewPos;
uniform float shininess = 32.0;
uniform vec3 tintColor = vec3(1.0, 1.0, 1.0);

vec3 CalcDirLight(DirLight light, vec3 normal, vec3 viewDir, vec3 baseRGB, vec3 specRGB)
{
    vec3 lightDir = normalize(-light.direction);
    float diff = max(dot(normal, lightDir), 0.0);

    vec3 reflectDir = reflect(-lightDir, normal);
    float spec = pow(max(dot(viewDir, reflectDir), 0.0), shininess);

    vec3 ambient  = light.ambient  * baseRGB;
    vec3 diffuse  = light.diffuse  * diff * baseRGB;
    vec3 specular = light.specular * spec * specRGB;

    return ambient + diffuse + specular;
}

void main()
{
    vec4 baseColor = (int(round(UseTexture)) != 0)
        ? texture(texture_diffuse1, TexCoords)
        : Color;

    vec3 specSample = (int(round(UseTexture)) != 0)
        ? texture(texture_specular1, TexCoords).rgb
        : vec3(0.3);

    // Fallback a iluminación limpia de sala si dirLight no fue configurado desde C++
    DirLight activeLight = dirLight;
    if (length(activeLight.ambient) < 0.0001 && length(activeLight.diffuse) < 0.0001)
    {
        activeLight.direction = vec3(-0.2, -1.0, -0.3);
        activeLight.ambient   = vec3(0.45, 0.45, 0.45);
        activeLight.diffuse   = vec3(0.75, 0.75, 0.75);
        activeLight.specular  = vec3(0.30, 0.30, 0.30);
    }

    vec3 norm = normalize(Normal);
    vec3 viewDir = normalize(viewPos - FragPos);

    vec3 result = CalcDirLight(activeLight, norm, viewDir, baseColor.rgb, specSample);
    FragColor = vec4(result * tintColor, baseColor.a);
}

#include "shader.h"
#include <iostream>

bool Shader::compile(const char* vert, const char* frag) {
    GLuint vs = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vs, 1, &vert, NULL);
    glCompileShader(vs);
    int ok; char log[512];
    glGetShaderiv(vs, GL_COMPILE_STATUS, &ok);
    if (!ok) { glGetShaderInfoLog(vs, 512, NULL, log); std::cerr << "VS: " << log << std::endl; return false; }

    GLuint fs = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fs, 1, &frag, NULL);
    glCompileShader(fs);
    glGetShaderiv(fs, GL_COMPILE_STATUS, &ok);
    if (!ok) { glGetShaderInfoLog(fs, 512, NULL, log); std::cerr << "FS: " << log << std::endl; return false; }

    id = glCreateProgram();
    glAttachShader(id, vs);
    glAttachShader(id, fs);
    glLinkProgram(id);
    glGetProgramiv(id, GL_LINK_STATUS, &ok);
    if (!ok) { glGetProgramInfoLog(id, 512, NULL, log); std::cerr << "Link: " << log << std::endl; return false; }

    glDeleteShader(vs);
    glDeleteShader(fs);
    return true;
}

//Вершинный шейдер (vertexShaderSrc)
const char* vertexShaderSrc = R"(
#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aTexCoord;

out vec3 FragPos;
out vec3 Normal;
out vec2 TexCoord;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

void main() {
    FragPos = vec3(model * vec4(aPos, 1.0));
    Normal = mat3(transpose(inverse(model))) * aNormal;
    TexCoord = aTexCoord;
    gl_Position = projection * view * vec4(FragPos, 1.0);
}
)";


//Инстансированный вершинный шейдер (instancedVertexShaderSrc)
const char* instancedVertexShaderSrc = R"(
#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aTexCoord;
layout(location = 3) in mat4 instanceMatrix;

out vec3 FragPos;
out vec3 Normal;
out vec2 TexCoord;

uniform mat4 view;
uniform mat4 projection;

void main() {
    FragPos = vec3(instanceMatrix * vec4(aPos, 1.0));
    Normal = mat3(transpose(inverse(instanceMatrix))) * aNormal;
    TexCoord = aTexCoord;
    gl_Position = projection * view * vec4(FragPos, 1.0);
}
)";


//Фрагментный шейдер (fragmentShaderSrc)
const char* fragmentShaderSrc = R"(
#version 330 core
out vec4 FragColor;

in vec3 FragPos;
in vec3 Normal;
in vec2 TexCoord;

uniform sampler2D tex;
uniform vec3 viewPos;
uniform vec3 objectColor;
uniform bool useTexture;

// Directional light
uniform vec3 dirLightDir;
uniform vec3 dirLightColor;
uniform float dirLightIntensity;

uniform vec3 ambient;

void main() {
    vec3 norm = normalize(Normal);
    vec3 viewDir = normalize(viewPos - FragPos);
    
    vec3 baseColor = useTexture ? texture(tex, TexCoord).rgb : objectColor;
    
    // Ambient
    vec3 result = ambient * baseColor;
    
    // Directional light
    vec3 lightDir = normalize(-dirLightDir);
    float diff = max(dot(norm, lightDir), 0.0);
    result += dirLightColor * diff * baseColor * dirLightIntensity;

    FragColor = vec4(result, 1.0);
}
)";



const char* groundShaderSrc = R"(
    #version 330 core
out vec4 FragColor;

in vec3 FragPos;
in vec3 Normal;
in vec2 TexCoord;

uniform sampler2D grassTex;
uniform vec3 viewPos;
uniform vec3 objectColor;
uniform bool useTexture;

// Directional light
uniform vec3 dirLightDir;
uniform vec3 dirLightColor;
uniform float dirLightIntensity;

uniform vec3 ambient;

void main() {
    vec3 norm = normalize(Normal);
    vec3 baseColor = texture(grassTex, TexCoord).rgb;

    // Ambient
    vec3 result = ambient * baseColor;
    
    // Directional light
    vec3 lightDir = normalize(-dirLightDir);
    float diff = max(dot(norm, lightDir), 0.0);
    result += dirLightColor * diff * baseColor * dirLightIntensity;
 
    FragColor = vec4(result, 1.0);
}
)";

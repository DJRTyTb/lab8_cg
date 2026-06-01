#include <GL/glew.h>

#include <SFML/Window.hpp>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <iostream>
#include <vector>
#include <cmath>
#include <random>
#include <ctime>

// =====================================================
// Vertex Shader
// =====================================================

const char* vertexShaderSource = R"glsl(
#version 410 core

layout (location = 0) in vec3 aPos;
layout (location = 1) in vec2 aTex;

out vec2 TexCoord;

void main()
{
    gl_Position = vec4(aPos, 1.0);
    TexCoord = aTex;
}
)glsl";

// =====================================================
// Tessellation Control Shader
// Задание 2:
// - Передача позиции камеры
// - Вычисление центра патча
// - LOD по расстоянию
// =====================================================

const char* tessellationControlShaderSource = R"glsl(
#version 410 core

layout(vertices = 4) out;

in vec2 TexCoord[];
out vec2 TextureCoord[];

uniform vec3 cameraPos;

void main()
{
    gl_out[gl_InvocationID].gl_Position =
        gl_in[gl_InvocationID].gl_Position;

    TextureCoord[gl_InvocationID] =
        TexCoord[gl_InvocationID];

    if(gl_InvocationID == 0)
    {
        vec3 p0 = gl_in[0].gl_Position.xyz;
        vec3 p1 = gl_in[1].gl_Position.xyz;
        vec3 p2 = gl_in[2].gl_Position.xyz;
        vec3 p3 = gl_in[3].gl_Position.xyz;

        vec3 center =
            (p0 + p1 + p2 + p3) * 0.25;

        float distanceToCamera =
            length(center - cameraPos);

        float maxLevel = 64.0;

        float tessLevel =
            clamp(
                maxLevel /
                (distanceToCamera * 0.15 + 1.0),
                1.0,
                maxLevel
            );

        gl_TessLevelOuter[0] = tessLevel;
        gl_TessLevelOuter[1] = tessLevel;
        gl_TessLevelOuter[2] = tessLevel;
        gl_TessLevelOuter[3] = tessLevel;

        gl_TessLevelInner[0] = tessLevel;
        gl_TessLevelInner[1] = tessLevel;
    }
}
)glsl";

// =====================================================
// Tessellation Evaluation Shader
// Задание 1:
// - Тесселяция
// - Карта высот
//
// Дополнительно:
// - Передача мировых координат
// для корректного вычисления нормалей
// =====================================================

const char* tessellationEvaluationShaderSource = R"glsl(
#version 410 core

layout(quads, fractional_even_spacing, ccw) in;

uniform sampler2D heightMap;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

in vec2 TextureCoord[];

out float Height;
out vec3 WorldPosition;

void main()
{
    float u = gl_TessCoord.x;
    float v = gl_TessCoord.y;

    vec4 p00 = gl_in[0].gl_Position;
    vec4 p01 = gl_in[1].gl_Position;
    vec4 p10 = gl_in[2].gl_Position;
    vec4 p11 = gl_in[3].gl_Position;

    vec4 p0 = mix(p00, p01, u);
    vec4 p1 = mix(p10, p11, u);

    vec4 position =
        mix(p0, p1, v);

    vec2 t00 = TextureCoord[0];
    vec2 t01 = TextureCoord[1];
    vec2 t10 = TextureCoord[2];
    vec2 t11 = TextureCoord[3];

    vec2 texCoord =
        mix(
            mix(t00, t01, u),
            mix(t10, t11, u),
            v
        );

    float heightValue =
        texture(heightMap, texCoord).r;

    Height = heightValue;

    position.y += heightValue * 2.0;

    vec4 worldPos =
        model * position;

    WorldPosition =
        worldPos.xyz;

    gl_Position =
        projection *
        view *
        worldPos;
}
)glsl";

// =====================================================
// Geometry Shader
// Задание 3:
// Отображение нормалей
//
// Исправлено:
// Нормали считаются по мировым координатам,
// а не по clip-space
// =====================================================

const char* geometryShaderSource = R"glsl(
#version 410 core

layout(triangles) in;
layout(triangle_strip, max_vertices = 9) out;

in float Height[];
in vec3 WorldPosition[];

out float HeightOut;
out vec3 VertexColor;

uniform bool showNormals;
uniform mat4 view;
uniform mat4 projection;

void main()
{
    for(int i = 0; i < 3; i++)
    {
        gl_Position = gl_in[i].gl_Position;

        HeightOut =
            Height[i];

        VertexColor =
            vec3(0.0);

        EmitVertex();
    }

    EndPrimitive();

    if(showNormals)
    {
        vec3 p0 = WorldPosition[0];
        vec3 p1 = WorldPosition[1];
        vec3 p2 = WorldPosition[2];

        vec3 center =
            (p0 + p1 + p2) / 3.0;

        vec3 normal =
            normalize(
                cross(
                    p1 - p0,
                    p2 - p0
                )
            );

        float normalLength = 0.5;

        vec3 offset =
            normal * normalLength;

        gl_Position =
            projection *
            view *
            vec4(center, 1.0);

        VertexColor =
            vec3(0.0, 1.0, 0.0);

        EmitVertex();

        gl_Position =
            projection *
            view *
            vec4(center + offset, 1.0);

        VertexColor =
            vec3(1.0, 0.0, 0.0);

        EmitVertex();

        gl_Position =
            projection *
            view *
            vec4(
                center +
                offset +
                vec3(0.001, 0.0, 0.0),
                1.0
            );

        VertexColor =
            vec3(1.0, 0.0, 0.0);

        EmitVertex();

        EndPrimitive();
    }
}
)glsl";

// =====================================================
// Fragment Shader
// =====================================================

const char* fragmentShaderSource = R"glsl(
#version 410 core

out vec4 FragColor;

in float HeightOut;
in vec3 VertexColor;

uniform bool showNormals;

void main()
{
    FragColor = vec4(mix(
                vec3(0.0, 0.75, 0.0),
                vec3(1.0, 1.0, 1.0),
                HeightOut), 1.0);
}
)glsl";

// =====================================================
// Структуры данных
// =====================================================

struct Camera
{
    glm::vec3 position;
    glm::vec3 front;
    glm::vec3 up;

    float yaw;
    float pitch;
};

struct UniformLocations
{
    GLint projection;
    GLint view;
    GLint model;

    GLint cameraPos;

    GLint showNormals;

    GLint heightMap;
};

// =====================================================
// Глобальные данные камеры
// =====================================================

Camera camera =
{
    glm::vec3(0.0f, 5.0f, 15.0f),
    glm::vec3(0.0f, 0.0f, -1.0f),
    glm::vec3(0.0f, 1.0f, 0.0f),
    -90.0f,
    0.0f
};

bool firstMouse = true;

int lastMouseX = 0;
int lastMouseY = 0;

// =====================================================
// Прототипы функций
// =====================================================

GLuint compileShader(
    GLenum shaderType,
    const char* source
);

GLuint createShaderProgram();

GLuint generateHeightMap();

void createTerrainPatch(
    GLuint& vao,
    GLuint& vbo
);

void updateCameraVectors();

void processMouseMovement(
    int mouseX,
    int mouseY
);

void processKeyboardInput();

void processEvents(
    sf::Window& window,
    bool& running,
    bool& showNormals,
    bool& nPressed
);

void uploadMatrices(
    GLuint program,
    const UniformLocations& uniforms,
    const sf::Window& window
);

void uploadUniforms(
    const UniformLocations& uniforms,
    bool showNormals
);

void renderTerrain(
    GLuint vao
);

UniformLocations getUniformLocations(
    GLuint program
);

void configureOpenGL();

void configureMouse(
    sf::Window& window
);

void centerMouseCursor(
    sf::Window& window
);

// =====================================================
// Компиляция отдельного шейдера
// =====================================================

GLuint compileShader(
    GLenum shaderType,
    const char* source
)
{
    GLuint shader =
        glCreateShader(shaderType);

    glShaderSource(
        shader,
        1,
        &source,
        nullptr
    );

    glCompileShader(shader);

    GLint success = 0;

    glGetShaderiv(
        shader,
        GL_COMPILE_STATUS,
        &success
    );

    if (!success)
    {
        char infoLog[1024];

        glGetShaderInfoLog(
            shader,
            sizeof(infoLog),
            nullptr,
            infoLog
        );

        std::cerr
            << "SHADER COMPILATION ERROR:\n"
            << infoLog
            << std::endl;

        glDeleteShader(shader);

        return 0;
    }

    return shader;
}

// =====================================================
// Создание полной шейдерной программы
// =====================================================

GLuint createShaderProgram()
{
    GLuint vertexShader =
        compileShader(
            GL_VERTEX_SHADER,
            vertexShaderSource
        );

    GLuint tessControlShader =
        compileShader(
            GL_TESS_CONTROL_SHADER,
            tessellationControlShaderSource
        );

    GLuint tessEvaluationShader =
        compileShader(
            GL_TESS_EVALUATION_SHADER,
            tessellationEvaluationShaderSource
        );

    GLuint geometryShader =
        compileShader(
            GL_GEOMETRY_SHADER,
            geometryShaderSource
        );

    GLuint fragmentShader =
        compileShader(
            GL_FRAGMENT_SHADER,
            fragmentShaderSource
        );

    GLuint program =
        glCreateProgram();

    glAttachShader(
        program,
        vertexShader
    );

    glAttachShader(
        program,
        tessControlShader
    );

    glAttachShader(
        program,
        tessEvaluationShader
    );

    glAttachShader(
        program,
        geometryShader
    );

    glAttachShader(
        program,
        fragmentShader
    );

    glLinkProgram(program);

    GLint success = 0;

    glGetProgramiv(
        program,
        GL_LINK_STATUS,
        &success
    );

    if (!success)
    {
        char infoLog[1024];

        glGetProgramInfoLog(
            program,
            sizeof(infoLog),
            nullptr,
            infoLog
        );

        std::cerr
            << "PROGRAM LINK ERROR:\n"
            << infoLog
            << std::endl;

        glDeleteProgram(program);

        program = 0;
    }

    glDeleteShader(vertexShader);
    glDeleteShader(tessControlShader);
    glDeleteShader(tessEvaluationShader);
    glDeleteShader(geometryShader);
    glDeleteShader(fragmentShader);

    return program;
}

// =====================================================
// Генерация процедурной карты высот 256x256
//
// Задание 1:
// карта высот допускается процедурной
// =====================================================

GLuint generateHeightMap()
{
    const int width = 256;
    const int height = 256;

    std::vector<unsigned char> data(
        width * height
    );

    std::mt19937 rng(
        static_cast<unsigned int>(
            std::time(nullptr)
            )
    );

    std::uniform_real_distribution<float>
        frequencyDist(5.0f, 20.0f);

    std::uniform_real_distribution<float>
        phaseDist(0.0f, 100.0f);

    float freqX = frequencyDist(rng);
    float freqY = frequencyDist(rng);

    float phaseX = phaseDist(rng);
    float phaseY = phaseDist(rng);

    for (int y = 0; y < height; ++y)
    {
        for (int x = 0; x < width; ++x)
        {
            float nx =
                static_cast<float>(x) /
                static_cast<float>(width);

            float ny =
                static_cast<float>(y) /
                static_cast<float>(height);

            float value =
                (
                    sin(nx * freqX + phaseX) *
                    cos(ny * freqY + phaseY)
                    + 1.0f
                    ) * 0.5f;

            data[
                static_cast<size_t>(y) *
                    width + x
            ] =
                static_cast<unsigned char>(
                    value * 255.0f
                    );
        }
    }

    GLuint texture = 0;

    glGenTextures(
        1,
        &texture
    );

    glBindTexture(
        GL_TEXTURE_2D,
        texture
    );

    glTexImage2D(
        GL_TEXTURE_2D,
        0,
        GL_RED,
        width,
        height,
        0,
        GL_RED,
        GL_UNSIGNED_BYTE,
        data.data()
    );

    glTexParameteri(
        GL_TEXTURE_2D,
        GL_TEXTURE_MIN_FILTER,
        GL_LINEAR
    );

    glTexParameteri(
        GL_TEXTURE_2D,
        GL_TEXTURE_MAG_FILTER,
        GL_LINEAR
    );

    glTexParameteri(
        GL_TEXTURE_2D,
        GL_TEXTURE_WRAP_S,
        GL_REPEAT
    );

    glTexParameteri(
        GL_TEXTURE_2D,
        GL_TEXTURE_WRAP_T,
        GL_REPEAT
    );

    glBindTexture(
        GL_TEXTURE_2D,
        0
    );

    return texture;
}

// =====================================================
// Создание патча 10x10 из 4 вершин
//
// Задание 1:
// патч 10х10
// =====================================================

void createTerrainPatch(
    GLuint& vao,
    GLuint& vbo
)
{
    float vertices[] =
    {
        -5.0f, 0.0f, -5.0f,   0.0f, 0.0f,
         5.0f, 0.0f, -5.0f,   1.0f, 0.0f,
        -5.0f, 0.0f,  5.0f,   0.0f, 1.0f,
         5.0f, 0.0f,  5.0f,   1.0f, 1.0f
    };

    glGenVertexArrays(
        1,
        &vao
    );

    glGenBuffers(
        1,
        &vbo
    );

    glBindVertexArray(vao);

    glBindBuffer(
        GL_ARRAY_BUFFER,
        vbo
    );

    glBufferData(
        GL_ARRAY_BUFFER,
        sizeof(vertices),
        vertices,
        GL_STATIC_DRAW
    );

    glVertexAttribPointer(
        0,
        3,
        GL_FLOAT,
        GL_FALSE,
        5 * sizeof(float),
        (void*)0
    );

    glEnableVertexAttribArray(0);

    glVertexAttribPointer(
        1,
        2,
        GL_FLOAT,
        GL_FALSE,
        5 * sizeof(float),
        (void*)(3 * sizeof(float))
    );

    glEnableVertexAttribArray(1);

    glBindVertexArray(0);
}

// =====================================================
// Пересчёт направления камеры
// =====================================================

void updateCameraVectors()
{
    glm::vec3 front{};

    front.x =
        cos(
            glm::radians(camera.yaw)
        ) *
        cos(
            glm::radians(camera.pitch)
        );

    front.y =
        sin(
            glm::radians(camera.pitch)
        );

    front.z =
        sin(
            glm::radians(camera.yaw)
        ) *
        cos(
            glm::radians(camera.pitch)
        );

    camera.front =
        glm::normalize(front);
}

// =====================================================
// Обработка движения мыши
//
// Задание 1:
// вращение камеры
// =====================================================

void processMouseMovement(
    int mouseX,
    int mouseY
)
{
    if (firstMouse)
    {
        lastMouseX = mouseX;
        lastMouseY = mouseY;

        firstMouse = false;
    }

    float xOffset =
        static_cast<float>(
            mouseX - lastMouseX
            );

    float yOffset =
        static_cast<float>(
            lastMouseY - mouseY
            );

    lastMouseX = mouseX;
    lastMouseY = mouseY;

    const float sensitivity =
        0.1f;

    xOffset *= sensitivity;
    yOffset *= sensitivity;

    camera.yaw += xOffset;
    camera.pitch += yOffset;

    if (camera.pitch > 89.0f)
    {
        camera.pitch = 89.0f;
    }

    if (camera.pitch < -89.0f)
    {
        camera.pitch = -89.0f;
    }

    updateCameraVectors();
}

// =====================================================
// Управление камерой
//
// WASD
// SPACE
// CTRL
// Q
// E
//
// Добавлено:
// Q/E движение вдоль локальной оси Y камеры
// =====================================================

void processKeyboardInput()
{
    float speed =
        sf::Keyboard::isKeyPressed(
            sf::Keyboard::LShift
        )
        ? 0.25f
        : 0.05f;

    glm::vec3 right =
        glm::normalize(
            glm::cross(
                camera.front,
                camera.up
            )
        );

    glm::vec3 localUp =
        glm::normalize(
            glm::cross(
                right,
                camera.front
            )
        );

    if (sf::Keyboard::isKeyPressed(sf::Keyboard::W))
    {
        camera.position +=
            speed * camera.front;
    }

    if (sf::Keyboard::isKeyPressed(sf::Keyboard::S))
    {
        camera.position -=
            speed * camera.front;
    }

    if (sf::Keyboard::isKeyPressed(sf::Keyboard::A))
    {
        camera.position -=
            speed * right;
    }

    if (sf::Keyboard::isKeyPressed(sf::Keyboard::D))
    {
        camera.position +=
            speed * right;
    }

    if (sf::Keyboard::isKeyPressed(sf::Keyboard::E))
    {
        camera.position +=
            speed * localUp;
    }

    if (sf::Keyboard::isKeyPressed(sf::Keyboard::Q))
    {
        camera.position -=
            speed * localUp;
    }

    if (sf::Keyboard::isKeyPressed(sf::Keyboard::Space))
    {
        camera.position +=
            speed * camera.up;
    }

    if (sf::Keyboard::isKeyPressed(sf::Keyboard::LControl))
    {
        camera.position -=
            speed * camera.up;
    }
}

// =====================================================
// Обработка событий окна
//
// Задание 1:
// вращение камеры
//
// Задание 3:
// переключение режима нормалей
// =====================================================

void processEvents(
    sf::Window& window,
    bool& running,
    bool& showNormals,
    bool& nPressed
)
{
    sf::Event event;

    while (window.pollEvent(event))
    {
        if (event.type == sf::Event::Closed)
        {
            running = false;
        }

        else if (event.type == sf::Event::Resized)
        {
            glViewport(
                0,
                0,
                event.size.width,
                event.size.height
            );
        }

        else if (event.type == sf::Event::MouseMoved)
        {
            processMouseMovement(
                event.mouseMove.x,
                event.mouseMove.y
            );
        }

        else if (event.type == sf::Event::KeyPressed)
        {
            if (
                event.key.code ==
                sf::Keyboard::Escape
                )
            {
                running = false;
            }

            if (
                event.key.code ==
                sf::Keyboard::N &&
                !nPressed
                )
            {
                showNormals =
                    !showNormals;

                nPressed = true;
            }
        }

        else if (event.type == sf::Event::KeyReleased)
        {
            if (
                event.key.code ==
                sf::Keyboard::N
                )
            {
                nPressed = false;
            }
        }
    }
}

// =====================================================
// Загрузка матриц камеры
//
// Задание 1:
// возможность свободно вращать камеру
// =====================================================

void uploadMatrices(
    GLuint program,
    const UniformLocations& uniforms,
    const sf::Window& window
)
{
    glm::mat4 projection =
        glm::perspective(
            glm::radians(45.0f),
            static_cast<float>(
                window.getSize().x
                ) /
            static_cast<float>(
                window.getSize().y
                ),
            0.1f,
            100.0f
        );

    glm::mat4 view =
        glm::lookAt(
            camera.position,
            camera.position +
            camera.front,
            camera.up
        );

    glm::mat4 model(1.0f);

    glUniformMatrix4fv(
        uniforms.projection,
        1,
        GL_FALSE,
        glm::value_ptr(
            projection
        )
    );

    glUniformMatrix4fv(
        uniforms.view,
        1,
        GL_FALSE,
        glm::value_ptr(
            view
        )
    );

    glUniformMatrix4fv(
        uniforms.model,
        1,
        GL_FALSE,
        glm::value_ptr(
            model
        )
    );
}

// =====================================================
// Загрузка uniform-переменных
//
// Задание 2:
// передача позиции камеры
//
// Задание 3:
// передача флага показа нормалей
// =====================================================

void uploadUniforms(
    const UniformLocations& uniforms,
    bool showNormals
)
{
    glUniform3fv(
        uniforms.cameraPos,
        1,
        glm::value_ptr(
            camera.position
        )
    );

    glUniform1i(
        uniforms.showNormals,
        showNormals
        ? 1
        : 0
    );

    glUniform1i(
        uniforms.heightMap,
        0
    );
}

// =====================================================
// Отрисовка патча
//
// Задание 1:
// отображение тесселяции
//
// Задание 2:
// адаптивный уровень детализации
// =====================================================

void renderTerrain(
    GLuint vao
)
{
    glBindVertexArray(
        vao
    );

    glPatchParameteri(
        GL_PATCH_VERTICES,
        4
    );

    glDrawArrays(
        GL_PATCHES,
        0,
        4
    );

    glBindVertexArray(0);
}

// =====================================================
// Получение всех uniform-локаций
//
// Дополнительная функция рефакторинга
// =====================================================

UniformLocations getUniformLocations(
    GLuint program
)
{
    UniformLocations uniforms{};

    uniforms.projection =
        glGetUniformLocation(
            program,
            "projection"
        );

    uniforms.view =
        glGetUniformLocation(
            program,
            "view"
        );

    uniforms.model =
        glGetUniformLocation(
            program,
            "model"
        );

    uniforms.cameraPos =
        glGetUniformLocation(
            program,
            "cameraPos"
        );

    uniforms.showNormals =
        glGetUniformLocation(
            program,
            "showNormals"
        );

    uniforms.heightMap =
        glGetUniformLocation(
            program,
            "heightMap"
        );

    return uniforms;
}

// =====================================================
// Настройка OpenGL
//
// Дополнительная функция рефакторинга
// =====================================================

void configureOpenGL()
{
    glEnable(
        GL_DEPTH_TEST
    );

    glPolygonMode(
        GL_FRONT_AND_BACK,
        GL_LINE
    );
}

// =====================================================
// Настройка мыши
//
// Дополнительная функция рефакторинга
// =====================================================

void configureMouse(
    sf::Window& window
)
{
    window.setMouseCursorGrabbed(
        true
    );

    window.setMouseCursorVisible(
        false
    );
}

// =====================================================
// Центрирование курсора
//
// Дополнительная функция рефакторинга
// =====================================================

void centerMouseCursor(
    sf::Window& window
)
{
    sf::Vector2i center(
        static_cast<int>(
            window.getSize().x / 2
            ),
        static_cast<int>(
            window.getSize().y / 2
            )
    );

    sf::Mouse::setPosition(
        center,
        window
    );

    lastMouseX = center.x;
    lastMouseY = center.y;
}

// =====================================================
// Главная функция
// =====================================================

int main()
{
    sf::ContextSettings settings;

    settings.depthBits = 24;
    settings.stencilBits = 8;
    settings.antialiasingLevel = 4;

    settings.majorVersion = 4;
    settings.minorVersion = 1;

    settings.attributeFlags =
        sf::ContextSettings::Core;

    sf::Window window(
        sf::VideoMode(1280, 720),
        "Lab 8: GPU Tessellation",
        sf::Style::Default,
        settings
    );

    window.setVerticalSyncEnabled(true);

    GLenum glewStatus =
        glewInit();

    if (glewStatus != GLEW_OK)
    {
        std::cerr
            << "Failed to initialize GLEW"
            << std::endl;

        return -1;
    }

    GLuint shaderProgram =
        createShaderProgram();

    if (shaderProgram == 0)
    {
        return -1;
    }

    GLuint terrainVAO = 0;
    GLuint terrainVBO = 0;

    createTerrainPatch(
        terrainVAO,
        terrainVBO
    );

    GLuint heightMapTexture =
        generateHeightMap();

    configureOpenGL();

    configureMouse(window);

    UniformLocations uniforms =
        getUniformLocations(
            shaderProgram
        );

    bool running = true;
    bool showNormals = false;
    bool nPressed = false;

    while (running)
    {
        processEvents(
            window,
            running,
            showNormals,
            nPressed
        );

        centerMouseCursor(
            window
        );

        processKeyboardInput();

        glClearColor(
            0.1f,
            0.1f,
            0.1f,
            1.0f
        );

        glClear(
            GL_COLOR_BUFFER_BIT |
            GL_DEPTH_BUFFER_BIT
        );

        glUseProgram(
            shaderProgram
        );

        uploadMatrices(
            shaderProgram,
            uniforms,
            window
        );

        uploadUniforms(
            uniforms,
            showNormals
        );

        glActiveTexture(
            GL_TEXTURE0
        );

        glBindTexture(
            GL_TEXTURE_2D,
            heightMapTexture
        );

        renderTerrain(
            terrainVAO
        );

        window.display();
    }

    glDeleteTextures(
        1,
        &heightMapTexture
    );

    glDeleteBuffers(
        1,
        &terrainVBO
    );

    glDeleteVertexArrays(
        1,
        &terrainVAO
    );

    glDeleteProgram(
        shaderProgram
    );

    return 0;
}
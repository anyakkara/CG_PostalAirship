#define _USE_MATH_DEFINES
#include <GL/glew.h>
#include <SFML/OpenGL.hpp>
#include <SFML/Window.hpp>
#include <SFML/Graphics.hpp>

#include <iostream>
#include <vector>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <algorithm>

#include "math_utils.h"
#include "obj_loader.h"
#include "shader.h"
#include "light.h"
#include "projectile.h"

const float FIELD_SIZE = 100.0f;
const float ROAD_WIDTH = 10.0f;

// ============ SLEIGH (PLAYER) ============
struct Sleigh {
    Vec3 position;
    float yaw, pitch;
    float speed;

    Sleigh() : yaw(0), pitch(0), speed(30.0f) {}

    Vec3 getForward() const {
        return Vec3(std::sin(yaw) * std::cos(pitch), -std::sin(pitch), std::cos(yaw) * std::cos(pitch));
    }
    Vec3 getRight() const { return Vec3(std::cos(yaw), 0, -std::sin(yaw)); }

    Mat4 getMatrix() const {
        return Mat4::translate(position.x, position.y, position.z) * Mat4::rotateY(yaw - M_PI / 2.0f) * Mat4::rotateX(pitch);
    }

    void update(float dt, bool fwd, bool back, bool left, bool right, bool up, bool down, bool pUp, bool pDown) {
        float mv = speed * dt, turn = 2.0f * dt, pt = 1.5f * dt;
        if (fwd) position = position + getForward() * mv;
        if (back) position = position - getForward() * mv;
        if (left) yaw += turn;
        if (right) yaw -= turn;
        if (up) position.y += mv;
        if (down) position.y -= mv;
        if (pUp) pitch += pt;
        if (pDown) pitch -= pt;

        pitch = std::max(-(float)M_PI / 6, std::min((float)M_PI / 6, pitch));
        position.y = std::max(5.0f, std::min(80.0f, position.y));
        position.x = std::max(-FIELD_SIZE, std::min(FIELD_SIZE, position.x));
        position.z = std::max(-FIELD_SIZE, std::min(FIELD_SIZE, position.z));
    }
};

// ============ RENDERER ============
class Renderer {
public:
    Shader mainShader, instancedShader, groundShader;
    DirectionalLight sunLight;

    bool init() {
        if (!mainShader.compile(vertexShaderSrc, fragmentShaderSrc)) return false;
        if (!instancedShader.compile(instancedVertexShaderSrc, fragmentShaderSrc)) return false;
        if (!groundShader.compile(vertexShaderSrc, groundShaderSrc)) return false;
        return true;
    }

    void setLightUniforms(Shader& s) {
        s.setVec3("dirLightDir", sunLight.direction);
        s.setVec3("dirLightColor", sunLight.color);
        s.setFloat("dirLightIntensity", sunLight.intensity);
        s.setVec3("ambient", Vec3(0.3f, 0.35f, 0.4f));

    }

    void cleanup() {
        mainShader.cleanup();
        instancedShader.cleanup();
    }
};



struct CrossRoadsGround {
    GLuint VAO, VBO, groundTexture;
    int vertexCount;;

    CrossRoadsGround() : VAO(0), VBO(0), groundTexture(0), vertexCount(0) {}

    void create(float size, int subdivs) {
        std::vector<float> verts;
        float step = size / subdivs, half = size / 2;

        for (int i = 0; i < subdivs; i++) {
            for (int j = 0; j < subdivs; j++) {
                float x0 = -half + i * step, z0 = -half + j * step;
                float x1 = x0 + step, z1 = z0 + step;

                // UV-координаты с тайлингом
                float uvScale = 0.05f; // Масштаб текстуры
                float u0 = x0 * uvScale;
                float v0 = z0 * uvScale;
                float u1 = x1 * uvScale;
                float v1 = z1 * uvScale;

                // Нормаль всегда направлена вверх (0, 1, 0)
                float nx = 0.0f;
                float ny = 1.0f;
                float nz = 0.0f;

                // Первый треугольник
                float t1[] = {
                    x0, 0, z0, nx, ny, nz, u0, v0,
                    x1, 0, z0, nx, ny, nz, u1, v0,
                    x1, 0, z1, nx, ny, nz, u1, v1
                };

                // Второй треугольник
                float t2[] = {
                    x0, 0, z0, nx, ny, nz, u0, v0,
                    x1, 0, z1, nx, ny, nz, u1, v1,
                    x0, 0, z1, nx, ny, nz, u0, v1
                };

                for (int k = 0; k < 24; k++) verts.push_back(t1[k]);
                for (int k = 0; k < 24; k++) verts.push_back(t2[k]);
            }
        }
        vertexCount = (int)verts.size() / 8;

        // Создание OpenGL объектов
        glGenVertexArrays(1, &VAO);
        glGenBuffers(1, &VBO);
        glBindVertexArray(VAO);
        glBindBuffer(GL_ARRAY_BUFFER, VBO);
        glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(float), verts.data(), GL_STATIC_DRAW);

        // Настройка атрибутов вершин
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(3 * sizeof(float)));
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(6 * sizeof(float)));
        glBindVertexArray(0);

        // Загрузка текстуры
        groundTexture = loadTexture("snow.jpg", true);

        std::cout << "SimpleGround created:" << std::endl;
        std::cout << "  - Texture ID: " << groundTexture << std::endl;
        std::cout << "  - Vertex count: " << vertexCount << std::endl;
        std::cout << "  - Size: " << size << "x" << size << std::endl;
        std::cout << "  - Subdivisions: " << subdivs << "x" << subdivs << std::endl;
    }

    void draw(Shader& s, const Mat4& view, const Mat4& proj, const Vec3& cam,
        const DirectionalLight& sunLight) {
        s.use();

        // Установка матриц
        s.setMat4("model", Mat4());
        s.setMat4("view", view);
        s.setMat4("projection", proj);
        s.setVec3("viewPos", cam);

        // Цвет объекта (если текстура не загружена)
        s.setVec3("objectColor", Vec3(0.8f, 0.8f, 0.8f));

        // Направленное освещение (солнце)
        s.setVec3("dirLightDir", sunLight.direction);
        s.setVec3("dirLightColor", sunLight.color);
        s.setFloat("dirLightIntensity", sunLight.intensity);

        // Фоновое освещение
        s.setVec3("ambient", Vec3(0.4f, 0.4f, 0.45f));

        // Активация и привязка текстуры
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, groundTexture);
        s.setInt("groundTex", 0);  // В шейдере: uniform sampler2D groundTex;

        // Отрисовка
        glBindVertexArray(VAO);
        glDrawArrays(GL_TRIANGLES, 0, vertexCount);
        glBindVertexArray(0);

        // Отключение текстуры
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, 0);
    }

    void cleanup() {
        if (VAO) glDeleteVertexArrays(1, &VAO);
        if (VBO) glDeleteBuffers(1, &VBO);
        if (groundTexture) {
            glDeleteTextures(1, &groundTexture);
            std::cout << "Deleted ground texture: " << groundTexture << std::endl;
        }
        VAO = VBO = groundTexture = 0;
        vertexCount = 0;
    }
};


// ============ MAIN ============
int main() {
    std::srand((unsigned)std::time(nullptr));

    sf::ContextSettings settings;
    settings.depthBits = 24;
    settings.stencilBits = 8;
    settings.majorVersion = 3;
    settings.minorVersion = 3;
    settings.attributeFlags = sf::ContextSettings::Core;

    sf::RenderWindow window(sf::VideoMode({ 1280, 720 }), "Sleigh Gift Delivery", sf::Style::Default, sf::State::Windowed, settings);
    window.setVerticalSyncEnabled(true);
    window.setActive(true);

    glewExperimental = GL_TRUE;
    if (glewInit() != GLEW_OK) { std::cerr << "GLEW failed" << std::endl; return -1; }

    glEnable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glClearColor(0.75f, 0.82f, 0.88f, 1.0f);

    Renderer renderer;
    if (!renderer.init()) return -1;

    std::cout << "\n=== Loading models ===" << std::endl;

    // Models
    Model sleighModel, treeModel, lampModel, giftModel;
    sleighModel.load("santa_sani.obj", "santa_sani.jpg", 7.0f);
    sleighModel.setupBuffers();

    treeModel.load("tree.obj", "tree.jpg", 30.0f);
    treeModel.setupBuffers();


    giftModel.load("gift_box.obj", "gift_box.png", 5.5f);
    giftModel.setupBuffers();

    // Instanced models
    InstancedModel houseInstanced;
    houseInstanced.load("house.obj", "house.png", 18.0f);

    InstancedModel duckInstanced;
    duckInstanced.load("duck.obj", "duck.png", 12.0f);

    InstancedModel snowmanInstanced;
    snowmanInstanced.load("snowman.obj", "snowman.png", 10.0f);

    // Ground
    CrossRoadsGround ground;
    ground.create(250.0f, 100);

    // Player
    Sleigh sleigh;
    sleigh.position = Vec3(0, 25, -40);

    // Projectile system
    ProjectileSystem projectiles;
    projectiles.init(&giftModel, 100);


    // ============ SETUP SCENE ============

    // Houses along the 4 roads - first 5 are targets, rest are decorative
    std::vector<Mat4> houseTransforms;
    std::vector<Vec3> housePositions;

    float houseDist = 35.0f;
    float houseSideOffset = 18.0f;

    // === TARGET HOUSES (первые 5) ===
    // Дом на +X дороге
    housePositions.push_back(Vec3(houseDist, 0, houseSideOffset));
    houseTransforms.push_back(Mat4::translate(houseDist, 0, houseSideOffset) * Mat4::rotateY(-(float)M_PI / 2));

    housePositions.push_back(Vec3(houseDist + 35, 0, -houseSideOffset));
    houseTransforms.push_back(Mat4::translate(houseDist + 35, 0, -houseSideOffset) * Mat4::rotateY((float)M_PI / 2));

    // Дом на -X дороге
    housePositions.push_back(Vec3(-houseDist, 0, -houseSideOffset));
    houseTransforms.push_back(Mat4::translate(-houseDist, 0, -houseSideOffset) * Mat4::rotateY((float)M_PI / 2));

    // Дом на +Z дороге
    housePositions.push_back(Vec3(-houseSideOffset, 0, houseDist));
    houseTransforms.push_back(Mat4::translate(-houseSideOffset, 0, houseDist) * Mat4::rotateY(0));

    // Дом на -Z дороге
    housePositions.push_back(Vec3(houseSideOffset, 0, -houseDist));
    houseTransforms.push_back(Mat4::translate(houseSideOffset, 0, -houseDist) * Mat4::rotateY((float)M_PI));

    houseInstanced.updateInstances(houseTransforms);


    // Collect occupied positions
    std::vector<Vec3> occupied;
    for (auto& hp : housePositions) occupied.push_back(hp);

    auto isFree = [&](float x, float z) -> bool {
        if (std::sqrt(x * x + z * z) < 25.0f) return false;
        for (auto& op : occupied) {
            float dx = x - op.x;
            float dz = z - op.z;
            float d = std::sqrt(dx * dx + dz * dz);
            if (d < 15.0f) return false;
        }

        return true;
        };

    // Decorations - flags and gingerbread men
    std::vector<Mat4> flagTransforms;
    std::vector<Mat4> gingerbreadTransforms;

    // Place decorations away from roads, houses and lamps
    for (int i = 0; i < 30; i++) {
        float x, z;
        int attempts = 0;

        do {
            // Случайные координаты в пределах игрового поля
            x = ((std::rand() % 1000) / 1000.0f - 0.5f) * FIELD_SIZE * 1.7f;
            z = ((std::rand() % 1000) / 1000.0f - 0.5f) * FIELD_SIZE * 1.7f;
            attempts++;
        } while (!isFree(x, z) && attempts < 30);

        if (attempts < 30) {
            float rotation = (std::rand() % 360) * (float)M_PI / 180.0f;
            float scale = 0.8f + (std::rand() % 40) / 100.0f; // Случайный масштаб 0.8-1.2

            if (i < 15) {
                
                flagTransforms.push_back(
                    Mat4::translate(x, 0, z) *
                    Mat4::rotateY(rotation) *
                    Mat4::scale(scale*0.3, scale * 0.3, scale * 0.3)  
                );
            }
            else {
                
                gingerbreadTransforms.push_back(
                    Mat4::translate(x, 0, z) *
                    Mat4::rotateY(rotation) *
                    Mat4::scale(scale, scale, scale)
                );
            }

            // Добавляем новую позицию в список занятых
            occupied.push_back(Vec3(x, 0, z));
        }
    }

    duckInstanced.updateInstances(flagTransforms);
    snowmanInstanced.updateInstances(gingerbreadTransforms);

    std::cout << "Placed " << flagTransforms.size() << " flags and " << gingerbreadTransforms.size() << " gingerbread men" << std::endl;

    // Sun
    renderer.sunLight.setDirection(-0.001f, -5.001f, -0.001f);
    renderer.sunLight.setColor(1.0f, 0.97f, 0.9f);
    renderer.sunLight.setIntensity(0.3f);

    // ============ GAME LOOP ============
    sf::Clock clock;
    float totalTime = 0;
    float shootCooldown = 0;
    int score = 0;

    std::cout << "\n========== CONTROLS ===========" << std::endl;
    std::cout << "W/S - Forward/Back" << std::endl;
    std::cout << "A/D - Turn" << std::endl;
    std::cout << "Space/Shift - Up/Down" << std::endl;
    std::cout << "Q/E - Pitch" << std::endl;
    std::cout << "F - Shoot gift" << std::endl;
    std::cout << "ESC - Exit" << std::endl;
    std::cout << "================================\n" << std::endl;

    while (window.isOpen()) {
        float dt = clock.restart().asSeconds();
        if (dt > 0.1f) dt = 0.1f;
        totalTime += dt;
        if (shootCooldown > 0) shootCooldown -= dt;

        while (const auto event = window.pollEvent()) {
            if (event->is<sf::Event::Closed>()) window.close();
            else if (const auto* r = event->getIf<sf::Event::Resized>())
                glViewport(0, 0, r->size.x, r->size.y);
            else if (const auto* k = event->getIf<sf::Event::KeyPressed>()) {
                if (k->code == sf::Keyboard::Key::Escape) window.close();
            }
        }

        // Падение подарков из саней
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::F) && shootCooldown <= 0) {
            Vec3 shootDir = Vec3(0, -1, 0); //вниз

            // Точка выброса - прямо под санями
            Vec3 spawnPos = sleigh.position + Vec3(0, -5, 0);

            // Скорость падения
            projectiles.shoot(spawnPos, shootDir, 5.0f);
            shootCooldown = 0.3f;

            std::cout << "Gift dropped!" << std::endl;
        }

        sleigh.update(dt,
            sf::Keyboard::isKeyPressed(sf::Keyboard::Key::W),
            sf::Keyboard::isKeyPressed(sf::Keyboard::Key::S),
            sf::Keyboard::isKeyPressed(sf::Keyboard::Key::A),
            sf::Keyboard::isKeyPressed(sf::Keyboard::Key::D),
            sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Space),
            sf::Keyboard::isKeyPressed(sf::Keyboard::Key::LShift),
            sf::Keyboard::isKeyPressed(sf::Keyboard::Key::E),
            sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Q));

        projectiles.update(dt);


        Vec3 camPos = sleigh.position - sleigh.getForward() * 22.0f + Vec3(0, 12, 0);
        Vec3 camTarget = sleigh.position + Vec3(0, 2, 0);

        sf::Vector2u ws = window.getSize();
        Mat4 proj = Mat4::perspective(60.0f * (float)M_PI / 180.0f, (float)ws.x / ws.y, 0.5f, 500.0f);
        Mat4 view = Mat4::lookAt(camPos, camTarget, Vec3(0, 1, 0));

        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        renderer.mainShader.use();
        renderer.setLightUniforms(renderer.mainShader);
        renderer.instancedShader.use();
        renderer.setLightUniforms(renderer.instancedShader);
        renderer.groundShader.use();
        renderer.setLightUniforms(renderer.groundShader);

        // Draw ground
        ground.draw(renderer.groundShader, view, proj, camPos, renderer.sunLight);

        // Draw tree
        renderer.mainShader.use();
        float treeHeight = 15.0f;
        Mat4 treeModelMatrix = Mat4::rotateX(-(float)M_PI / 2) * Mat4::translate(0, 0, treeHeight);
        renderer.mainShader.setMat4("model", treeModelMatrix);
        renderer.mainShader.setMat4("view", view);
        renderer.mainShader.setMat4("projection", proj);
        renderer.mainShader.setVec3("viewPos", camPos);
        renderer.mainShader.setInt("useTexture", 1);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, treeModel.texture);
        renderer.mainShader.setInt("tex", 0);
        treeModel.draw();

        // Draw houses
        renderer.instancedShader.use();
        renderer.instancedShader.setMat4("view", view);
        renderer.instancedShader.setMat4("projection", proj);
        renderer.instancedShader.setVec3("viewPos", camPos);
        renderer.instancedShader.setInt("useTexture", 1);
        glBindTexture(GL_TEXTURE_2D, houseInstanced.baseModel.texture);
        renderer.instancedShader.setInt("tex", 0);
        houseInstanced.draw();

        // Draw decorations
        glBindTexture(GL_TEXTURE_2D, duckInstanced.baseModel.texture);
        duckInstanced.draw();
        glBindTexture(GL_TEXTURE_2D, snowmanInstanced.baseModel.texture);
        snowmanInstanced.draw();


        // Draw sleigh
        renderer.mainShader.use();
        renderer.mainShader.setMat4("model", sleigh.getMatrix());
        glBindTexture(GL_TEXTURE_2D, sleighModel.texture);
        sleighModel.draw();

        // Draw projectiles
        projectiles.render(renderer.instancedShader, view, proj, camPos);

        

        window.display();
    }

    // Cleanup
    sleighModel.cleanup();
    treeModel.cleanup();
    lampModel.cleanup();
    giftModel.cleanup();
    houseInstanced.cleanup();
    duckInstanced.cleanup();
    snowmanInstanced.cleanup();
    ground.cleanup();
    projectiles.cleanup();
    renderer.cleanup();

    return 0;
}

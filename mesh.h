#ifndef MESH_H
#define MESH_H

#include <GL/glew.h>
#include <vector>
#include <string>
#include "math_utils.h"

// описание одной вершины
struct Vertex3D { 
    Vec3 position; // позиция в 3D-пространстве
    Vec3 normal;   // нормаль вершины
    Vec2 texCoord; // текстурные координаты (UV)
};

// ======================= MESH CLASS =======================
class Mesh {
public:
    std::vector<Vertex3D> vertices; // массив вершин
    GLuint VAO, VBO; // Vertex Array Object, Vertex Buffer Object

    Mesh() : VAO(0), VBO(0) {}

    void setup();   // создаёт VAO и VBO, загружает вершины в видеопамять, настраивает glVertexAttribPointer
    void draw();    // вызывается каждый кадр
    void cleanup(); // освобождение ресурсов GPU

    // границы меша
    Vec3 minBounds, maxBounds; // minBounds - минимальная точка меша, maxBounds - максимальная точка меша
    void calculateBounds();
    Vec3 getCenter() const;
    Vec3 getSize() const;
};

// ======================= OBJ LOADER =======================
bool loadOBJ(const std::string& path, Mesh& mesh);

// ======================= PROCEDURAL MESH GENERATORS =======================
void createCube(Mesh& mesh, float size = 1.0f);
void createPlane(Mesh& mesh, float size = 50.0f, int subdivisions = 10);
void createCone(Mesh& mesh, float radius = 1.0f, float height = 2.0f, int segments = 16);
void createCylinder(Mesh& mesh, float radius = 0.5f, float height = 1.0f, int segments = 16);
void createSphere(Mesh& mesh, float radius = 1.0f, int rings = 16, int segments = 16);
void createEllipsoid(Mesh& mesh, float rx = 1.0f, float ry = 0.5f, float rz = 0.5f, int rings = 16, int segments = 16);
void createDisc(Mesh& mesh, float radius = 1.0f, int segments = 32);

#endif // MESH_H
#pragma once

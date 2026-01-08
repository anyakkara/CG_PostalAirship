#include "obj_loader.h"
#include <SFML/Graphics.hpp>
#include <fstream>
#include <sstream>
#include <iostream>
#include <algorithm>

void Model::load(const std::string& objPath, const std::string& texPath, float targetSize) {
    std::vector<Vec3> positions; // координаты вершины (x,y,z)
    std::vector<Vec3> normals;   // нормаль (для освещения)
    std::vector<Vec2> texcoords; // текстурные координаты (u,v)

    std::ifstream file(objPath);
    if (!file.is_open()) {
        std::cerr << "Cannot open: " << objPath << std::endl;
        return;
    }

    std::string line;
    while (std::getline(file, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::istringstream iss(line);
        std::string prefix;
        iss >> prefix;

        if (prefix == "v") { // v  0.0 0.0 0.0 - вершина (position)
            Vec3 p; iss >> p.x >> p.y >> p.z;
            positions.push_back(p);
        }
        else if (prefix == "vt") { // vt 0.0 0.0 - текстурные координаты
            Vec2 t; iss >> t.x >> t.y;
            t.y = 1.0f - t.y;
            texcoords.push_back(t);
        }
        else if (prefix == "vn") { // vn 0.0 1.0 0.0 - нормаль
            Vec3 n; iss >> n.x >> n.y >> n.z;
            normals.push_back(n);
        }
        else if (prefix == "f") {                // f  1/1/1 2/2/2 3/3/3 - грань (индексы вершин/текстур/нормалей)
            std::vector<std::string> tokens;     // Каждая вершина: индекс_позиции/индекс_текстуры/индекс_нормали
            std::string tok;
            while (iss >> tok) tokens.push_back(tok);

            for (size_t i = 1; i + 1 < tokens.size(); i++) {
                std::string face[3] = { tokens[0], tokens[i], tokens[i + 1] };
                for (int j = 0; j < 3; j++) {
                    Vertex v;
                    int pi = 0, ti = 0, ni = 0;
                    std::string& f = face[j];
                    size_t s1 = f.find('/');
                    if (s1 == std::string::npos) {
                        pi = std::stoi(f);
                    }
                    else {
                        pi = std::stoi(f.substr(0, s1));
                        size_t s2 = f.find('/', s1 + 1);
                        if (s2 == std::string::npos) {
                            if (s1 + 1 < f.size()) ti = std::stoi(f.substr(s1 + 1));
                        }
                        else {
                            if (s2 > s1 + 1) ti = std::stoi(f.substr(s1 + 1, s2 - s1 - 1));
                            if (s2 + 1 < f.size()) ni = std::stoi(f.substr(s2 + 1));
                        }
                    }
                    if (pi < 0) pi = (int)positions.size() + pi + 1;
                    if (ti < 0) ti = (int)texcoords.size() + ti + 1;
                    if (ni < 0) ni = (int)normals.size() + ni + 1;

                    if (pi > 0 && pi <= (int)positions.size()) v.position = positions[pi - 1];
                    if (ti > 0 && ti <= (int)texcoords.size()) v.texCoord = texcoords[ti - 1];
                    if (ni > 0 && ni <= (int)normals.size()) v.normal = normals[ni - 1];
                    vertices.push_back(v);
                }
            }
        }
    }
    file.close();

    if (!vertices.empty()) {
        // Инициализируем границы первой вершиной
        minBound = maxBound = vertices[0].position; 

        // Проходим по всем вершинам, находим min/max по каждой оси
        for (auto& v : vertices) {
            minBound.x = std::min(minBound.x, v.position.x);
            minBound.y = std::min(minBound.y, v.position.y);
            minBound.z = std::min(minBound.z, v.position.z);
            maxBound.x = std::max(maxBound.x, v.position.x);
            maxBound.y = std::max(maxBound.y, v.position.y);
            maxBound.z = std::max(maxBound.z, v.position.z);
        }

        Vec3 center = getCenter();
        Vec3 size = getSize();
        float maxDim = std::max({ size.x, size.y, size.z }); // Наибольший размер
        float scale = targetSize / maxDim; // Коэффициент масштабирования

        //Центрирование и масштабирование вершин
        float newMinY = 1e9f;
        for (auto& v : vertices) {
            v.position.x = (v.position.x - center.x) * scale;
            v.position.y = (v.position.y - center.y) * scale;
            v.position.z = (v.position.z - center.z) * scale;
            newMinY = std::min(newMinY, v.position.y);
        }

        //Поднятие модели так, чтобы основание было на Y=0
        for (auto& v : vertices) v.position.y -= newMinY;


        //Пересчёт границ после трансформаций
        minBound = maxBound = vertices[0].position;
        for (auto& v : vertices) {
            minBound.x = std::min(minBound.x, v.position.x);
            minBound.y = std::min(minBound.y, v.position.y);
            minBound.z = std::min(minBound.z, v.position.z);
            maxBound.x = std::max(maxBound.x, v.position.x);
            maxBound.y = std::max(maxBound.y, v.position.y);
            maxBound.z = std::max(maxBound.z, v.position.z);
        }

        //Вычисление нормалей
        if (normals.empty()) {
            for (size_t i = 0; i + 2 < vertices.size(); i += 3) {
                Vec3 e1 = vertices[i + 1].position - vertices[i].position;
                Vec3 e2 = vertices[i + 2].position - vertices[i].position;
                Vec3 n = e1.cross(e2).normalize();
                vertices[i].normal = vertices[i + 1].normal = vertices[i + 2].normal = n;
            }
        }
    }

    texture = loadTexture(texPath);
    std::cout << "Loaded: " << objPath << " (" << vertices.size() << " verts)" << std::endl;
}


//настройка вершинных буферов OpenGL (VAO и VBO)
//VBO (Vertex Buffer Object) - буфер в памяти GPU,хранит данные вершин (позиции, нормали, UV)
//VAO (Vertex Array Object) - "Контейнер" для настроек атрибутов вершин, сохраняет настройки glVertexAttribPointer
void Model::setupBuffers() {
    //Создание объектов OpenGL
    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);

    //Активация объектов
    glBindVertexArray(VAO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);

    //Загрузка данных в буфер
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex), vertices.data(), GL_STATIC_DRAW);
    
    //Настройка атрибута 0 (позиция)
    glEnableVertexAttribArray(0);//включаем атрибут с индексом 0
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)0);

    //Настройка атрибута 1 (нормаль)
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, normal));
    
    //Настройка атрибута 2 (текстурные координаты)
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, texCoord));
    
    //Отвязывание VAO
    glBindVertexArray(0);
}


void Model::draw() {
    glBindVertexArray(VAO); //активирует VAO данной модели
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)vertices.size()); //рисование модели
    glBindVertexArray(0); //отвязывает текущий VAO
}

//освобождение видеопамяти
void Model::cleanup() {
    if (VAO) glDeleteVertexArrays(1, &VAO); 
    if (VBO) glDeleteBuffers(1, &VBO);
    if (texture) glDeleteTextures(1, &texture);
}


//код инстансированных моделей
void InstancedModel::load(const std::string& objPath, const std::string& texPath, float targetSize) {
    baseModel.load(objPath, texPath, targetSize); //базовая модель (вершины, текстура)

    //создание OpenGL объектов
    glGenVertexArrays(1, &baseModel.VAO);
    glGenBuffers(1, &baseModel.VBO);
    glGenBuffers(1, &instanceVBO); //instanceVBO для матриц инстансов

    //активация VAO
    glBindVertexArray(baseModel.VAO);

    //загрузка вершин в VBO
    glBindBuffer(GL_ARRAY_BUFFER, baseModel.VBO);
    glBufferData(GL_ARRAY_BUFFER, baseModel.vertices.size() * sizeof(Vertex), baseModel.vertices.data(), GL_STATIC_DRAW);

    //настройка атрибутов
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, normal));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, texCoord));

    //переключение на instanceVBO
    glBindBuffer(GL_ARRAY_BUFFER, instanceVBO);
    //настройка атрибутов для матриц
    for (int i = 0; i < 4; i++) {
        glEnableVertexAttribArray(3 + i);
        glVertexAttribPointer(3 + i, 4, GL_FLOAT, GL_FALSE, sizeof(Mat4), (void*)(i * sizeof(float) * 4));
        glVertexAttribDivisor(3 + i, 1);//брать новое значение для КАЖДОГО ЭКЗЕМПЛЯРА
    }

    glBindVertexArray(0);
}

//обновляет матрицы трансформации для всех экземпляров
void InstancedModel::updateInstances(const std::vector<Mat4>& newTransforms) {
    transforms = newTransforms;
    glBindBuffer(GL_ARRAY_BUFFER, instanceVBO);
    glBufferData(GL_ARRAY_BUFFER, transforms.size() * sizeof(Mat4), transforms.data(), GL_DYNAMIC_DRAW);
}

void InstancedModel::draw() {
    if (transforms.empty()) return;
    glBindVertexArray(baseModel.VAO);
    glDrawArraysInstanced(GL_TRIANGLES, 0, (GLsizei)baseModel.vertices.size(), (GLsizei)transforms.size());
    glBindVertexArray(0);
}

void InstancedModel::cleanup() {
    if (instanceVBO) glDeleteBuffers(1, &instanceVBO);
    baseModel.cleanup();
}


//функция загрузки и подготовки 2D-текстур из файлов изображений
GLuint loadTexture(const std::string& path, bool flipVertical) {
    sf::Image image;
    if (!image.loadFromFile(path)) {
        std::cerr << "Cannot load texture: " << path << std::endl;
        GLuint tex;
        glGenTextures(1, &tex);
        glBindTexture(GL_TEXTURE_2D, tex);
        unsigned char white[] = { 200, 200, 200, 255 };
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, white); //создаёт текстуру 1×1 пиксель как заглушку
        return tex;
    }

    //переворот изображения - без переворота: Текстура будет отображаться вверх ногами!
    if (flipVertical) {
        image.flipVertically();
    }

    //создание текстуры OpenGL
    GLuint tex;
    glGenTextures(1, &tex); //создаёт 1 текстуру в видеопамяти, сохраняет ID в tex
    glBindTexture(GL_TEXTURE_2D, tex); //активирует эту текстуру для настройки

    //загрузка данных пикселей в GPU
    sf::Vector2u sz = image.getSize();
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, sz.x, sz.y, 0, GL_RGBA, GL_UNSIGNED_BYTE, image.getPixelsPtr());
    
    //настройка параметров текстуры - указывает, как вести себя при текстурных координатах за пределами [0, 1]
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);

    //настройка фильтрации
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    //генерация мипмапов; мипмапы - предварительно вычисленные уменьшенные версии текстуры
    glGenerateMipmap(GL_TEXTURE_2D);
    return tex;
}
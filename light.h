#ifndef LIGHT_H
#define LIGHT_H

#include "math_utils.h"
#include "obj_loader.h"
#include <string>

// Ќаправленный источник света (солнце) - без модели
class DirectionalLight {
public:
    Vec3 direction;
    Vec3 color;
    float intensity;

    DirectionalLight() : direction(-0.01f, -0.01f, -0.01f), color(1, 0.95f, 0.9f), intensity(0.8f) {
        direction = direction.normalize();
    }

    void setDirection(float x, float y, float z) { direction = Vec3(x, y, z).normalize(); }
    void setColor(float r, float g, float b) { color = Vec3(r, g, b); }
    void setIntensity(float i) { intensity = i; }
};

#endif
#pragma once

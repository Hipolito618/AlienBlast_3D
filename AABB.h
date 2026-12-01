#ifndef AABB_H
#define AABB_H

#include <glm/glm.hpp>
#include "Model.h"

#include <algorithm>
#include <iomanip>
#include <iostream>
#include <limits>
#include <string>

struct AABB {
    glm::vec3 min;
    glm::vec3 max;

    glm::vec3 Center() const { return (min + max) * 0.5f; }
    glm::vec3 Size() const { return max - min; }
    glm::vec3 HalfExtents() const { return (max - min) * 0.5f; }
};

inline AABB GenerateBoundingBox(const Mesh& mesh)
{
    AABB box;
    box.min = glm::vec3(std::numeric_limits<float>::max());
    box.max = glm::vec3(std::numeric_limits<float>::lowest());

    if (mesh.vertices.empty())
    {
        box.min = glm::vec3(0.0f);
        box.max = glm::vec3(0.0f);
        return box;
    }

    for (const Vertex& v : mesh.vertices)
    {
        box.min = glm::min(box.min, v.Position);
        box.max = glm::max(box.max, v.Position);
    }
    return box;
}

inline AABB GenerateBoundingBox(const Model& model)
{
    AABB box;
    box.min = glm::vec3(std::numeric_limits<float>::max());
    box.max = glm::vec3(std::numeric_limits<float>::lowest());

    bool hasVertices = false;
    for (const Mesh& mesh : model.meshes)
    {
        for (const Vertex& v : mesh.vertices)
        {
            hasVertices = true;
            box.min = glm::min(box.min, v.Position);
            box.max = glm::max(box.max, v.Position);
        }
    }

    if (!hasVertices)
    {
        box.min = glm::vec3(0.0f);
        box.max = glm::vec3(0.0f);
    }
    return box;
}

inline AABB TransformAABB(const AABB& localBox, const glm::mat4& transform)
{
    glm::vec3 corners[8] = {
        glm::vec3(localBox.min.x, localBox.min.y, localBox.min.z),
        glm::vec3(localBox.max.x, localBox.min.y, localBox.min.z),
        glm::vec3(localBox.min.x, localBox.max.y, localBox.min.z),
        glm::vec3(localBox.max.x, localBox.max.y, localBox.min.z),
        glm::vec3(localBox.min.x, localBox.min.y, localBox.max.z),
        glm::vec3(localBox.max.x, localBox.min.y, localBox.max.z),
        glm::vec3(localBox.min.x, localBox.max.y, localBox.max.z),
        glm::vec3(localBox.max.x, localBox.max.y, localBox.max.z)
    };

    AABB worldBox;
    worldBox.min = glm::vec3(std::numeric_limits<float>::max());
    worldBox.max = glm::vec3(std::numeric_limits<float>::lowest());

    for (const glm::vec3& c : corners)
    {
        glm::vec3 wc = glm::vec3(transform * glm::vec4(c, 1.0f));
        worldBox.min = glm::min(worldBox.min, wc);
        worldBox.max = glm::max(worldBox.max, wc);
    }
    return worldBox;
}

inline bool AABBIntersect(const AABB& a, const AABB& b)
{
    return (a.min.x <= b.max.x && a.max.x >= b.min.x) &&
           (a.min.y <= b.max.y && a.max.y >= b.min.y) &&
           (a.min.z <= b.max.z && a.max.z >= b.min.z);
}

inline void PrintModelBoundingBox(const std::string& label, const AABB& box)
{
    glm::vec3 dim = box.Size();
    std::cout << std::fixed << std::setprecision(4)
              << "[BoundingBox] " << label << "\n"
              << "  min=(" << box.min.x << ", " << box.min.y << ", " << box.min.z << ")\n"
              << "  max=(" << box.max.x << ", " << box.max.y << ", " << box.max.z << ")\n"
              << "  dim(width=" << dim.x << ", height=" << dim.y << ", depth=" << dim.z << ")\n";
}

#endif

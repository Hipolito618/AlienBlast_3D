#ifndef SCENE_GEOMETRY_H
#define SCENE_GEOMETRY_H

#include "glad/glad.h"
#include <glm/glm.hpp>
#include "Mesh.h"

#include <cmath>
#include <vector>

inline Vertex MakeColoredVertex(const glm::vec3& pos,
                                const glm::vec3& normal,
                                const glm::vec4& color,
                                const glm::vec2& uv = glm::vec2(0.0f))
{
    Vertex v{};
    v.Position = pos;
    v.Normal = normal;
    v.Color = color;
    v.TexCoords = uv;
    v.Tangent = glm::vec3(1.0f, 0.0f, 0.0f);
    v.Bitangent = glm::vec3(0.0f, 0.0f, 1.0f);
    for (int i = 0; i < MAX_BONE_INFLUENCE; ++i)
    {
        v.m_BoneIDs[i] = -1;
        v.m_Weights[i] = 0.0f;
    }
    v.useDiffuseTexture = 0.0f;
    return v;
}

inline void AppendQuad(std::vector<Vertex>& verts,
                       std::vector<unsigned int>& inds,
                       const glm::vec3& p0,
                       const glm::vec3& p1,
                       const glm::vec3& p2,
                       const glm::vec3& p3,
                       const glm::vec3& normal,
                       const glm::vec4& color)
{
    unsigned int base = static_cast<unsigned int>(verts.size());
    verts.push_back(MakeColoredVertex(p0, normal, color, glm::vec2(0.0f, 0.0f)));
    verts.push_back(MakeColoredVertex(p1, normal, color, glm::vec2(1.0f, 0.0f)));
    verts.push_back(MakeColoredVertex(p2, normal, color, glm::vec2(1.0f, 1.0f)));
    verts.push_back(MakeColoredVertex(p3, normal, color, glm::vec2(0.0f, 1.0f)));

    inds.push_back(base + 0);
    inds.push_back(base + 1);
    inds.push_back(base + 2);
    inds.push_back(base + 0);
    inds.push_back(base + 2);
    inds.push_back(base + 3);
}

inline void AppendBox(std::vector<Vertex>& verts,
                      std::vector<unsigned int>& inds,
                      const glm::vec3& mn,
                      const glm::vec3& mx,
                      const glm::vec4& color)
{
    // +Z
    AppendQuad(verts, inds,
               {mn.x, mn.y, mx.z}, {mx.x, mn.y, mx.z}, {mx.x, mx.y, mx.z}, {mn.x, mx.y, mx.z},
               {0.0f, 0.0f, 1.0f}, color);
    // -Z
    AppendQuad(verts, inds,
               {mx.x, mn.y, mn.z}, {mn.x, mn.y, mn.z}, {mn.x, mx.y, mn.z}, {mx.x, mx.y, mn.z},
               {0.0f, 0.0f, -1.0f}, color);
    // +X
    AppendQuad(verts, inds,
               {mx.x, mn.y, mx.z}, {mx.x, mn.y, mn.z}, {mx.x, mx.y, mn.z}, {mx.x, mx.y, mx.z},
               {1.0f, 0.0f, 0.0f}, color);
    // -X
    AppendQuad(verts, inds,
               {mn.x, mn.y, mn.z}, {mn.x, mn.y, mx.z}, {mn.x, mx.y, mx.z}, {mn.x, mx.y, mn.z},
               {-1.0f, 0.0f, 0.0f}, color);
    // +Y
    AppendQuad(verts, inds,
               {mn.x, mx.y, mx.z}, {mx.x, mx.y, mx.z}, {mx.x, mx.y, mn.z}, {mn.x, mx.y, mn.z},
               {0.0f, 1.0f, 0.0f}, color);
    // -Y
    AppendQuad(verts, inds,
               {mn.x, mn.y, mn.z}, {mx.x, mn.y, mn.z}, {mx.x, mn.y, mx.z}, {mn.x, mn.y, mx.z},
               {0.0f, -1.0f, 0.0f}, color);
}

inline Mesh CreateArcadeRoomMesh(float halfW, float height, float halfD)
{
    std::vector<Vertex> verts;
    std::vector<unsigned int> inds;
    std::vector<Texture> textures;

    // Piso cuadriculado estilo alfombra arcade oscura
    const float tileSize = 1.0f;
    int tilesX = static_cast<int>(std::round((halfW * 2.0f) / tileSize));
    int tilesZ = static_cast<int>(std::round((halfD * 2.0f) / tileSize));
    float dx = (halfW * 2.0f) / static_cast<float>(tilesX);
    float dz = (halfD * 2.0f) / static_cast<float>(tilesZ);

    for (int ix = 0; ix < tilesX; ++ix)
    {
        for (int iz = 0; iz < tilesZ; ++iz)
        {
            float x0 = -halfW + ix * dx;
            float x1 = x0 + dx;
            float z0 = -halfD + iz * dz;
            float z1 = z0 + dz;

            bool even = ((ix + iz) % 2 == 0);
            glm::vec4 floorCol = even
                ? glm::vec4(0.11f, 0.12f, 0.22f, 1.0f)
                : glm::vec4(0.15f, 0.15f, 0.29f, 1.0f);

            AppendQuad(verts, inds,
                       {x0, 0.0f, z1}, {x1, 0.0f, z1}, {x1, 0.0f, z0}, {x0, 0.0f, z0},
                       {0.0f, 1.0f, 0.0f}, floorCol);
        }
    }

    // Techo completamente cerrado
    glm::vec4 ceilingCol(0.08f, 0.08f, 0.14f, 1.0f);
    AppendQuad(verts, inds,
               {-halfW, height, -halfD}, {halfW, height, -halfD}, {halfW, height, halfD}, {-halfW, height, halfD},
               {0.0f, -1.0f, 0.0f}, ceilingCol);

    // Franjas luminosas decorativas en el techo
    glm::vec4 ceilingStripCol(0.24f, 0.28f, 0.55f, 1.0f);
    AppendQuad(verts, inds,
               {-halfW + 0.6f, height - 0.01f, -halfD + 0.6f},
               {-halfW + 0.85f, height - 0.01f, -halfD + 0.6f},
               {-halfW + 0.85f, height - 0.01f, halfD - 0.6f},
               {-halfW + 0.6f, height - 0.01f, halfD - 0.6f},
               {0.0f, -1.0f, 0.0f}, ceilingStripCol);
    AppendQuad(verts, inds,
               {halfW - 0.85f, height - 0.01f, -halfD + 0.6f},
               {halfW - 0.6f, height - 0.01f, -halfD + 0.6f},
               {halfW - 0.6f, height - 0.01f, halfD - 0.6f},
               {halfW - 0.85f, height - 0.01f, halfD - 0.6f},
               {0.0f, -1.0f, 0.0f}, ceilingStripCol);

    // 4 paredes cerradas (sin huecos al vacío)
    glm::vec4 wallNorthSouth(0.14f, 0.15f, 0.26f, 1.0f);
    glm::vec4 wallEastWest(0.12f, 0.13f, 0.23f, 1.0f);

    // Pared frontal / norte (Z = -halfD, normal +Z)
    AppendQuad(verts, inds,
               {-halfW, 0.0f, -halfD}, {halfW, 0.0f, -halfD}, {halfW, height, -halfD}, {-halfW, height, -halfD},
               {0.0f, 0.0f, 1.0f}, wallNorthSouth);
    // Pared trasera / sur (Z = +halfD, normal -Z)
    AppendQuad(verts, inds,
               {halfW, 0.0f, halfD}, {-halfW, 0.0f, halfD}, {-halfW, height, halfD}, {halfW, height, halfD},
               {0.0f, 0.0f, -1.0f}, wallNorthSouth);
    // Pared izquierda (X = -halfW, normal +X)
    AppendQuad(verts, inds,
               {-halfW, 0.0f, halfD}, {-halfW, 0.0f, -halfD}, {-halfW, height, -halfD}, {-halfW, height, halfD},
               {1.0f, 0.0f, 0.0f}, wallEastWest);
    // Pared derecha (X = +halfW, normal -X)
    AppendQuad(verts, inds,
               {halfW, 0.0f, -halfD}, {halfW, 0.0f, halfD}, {halfW, height, halfD}, {halfW, height, -halfD},
               {-1.0f, 0.0f, 0.0f}, wallEastWest);

    // Zócalos / molduras neón en las 4 paredes para dar referencia visual
    glm::vec4 trimCol(0.32f, 0.18f, 0.52f, 1.0f);
    const float trimH = 0.28f;
    const float eps = 0.01f;
    AppendQuad(verts, inds,
               {-halfW, 0.0f, -halfD + eps}, {halfW, 0.0f, -halfD + eps}, {halfW, trimH, -halfD + eps}, {-halfW, trimH, -halfD + eps},
               {0.0f, 0.0f, 1.0f}, trimCol);
    AppendQuad(verts, inds,
               {halfW, 0.0f, halfD - eps}, {-halfW, 0.0f, halfD - eps}, {-halfW, trimH, halfD - eps}, {halfW, trimH, halfD - eps},
               {0.0f, 0.0f, -1.0f}, trimCol);
    AppendQuad(verts, inds,
               {-halfW + eps, 0.0f, halfD}, {-halfW + eps, 0.0f, -halfD}, {-halfW + eps, trimH, -halfD}, {-halfW + eps, trimH, halfD},
               {1.0f, 0.0f, 0.0f}, trimCol);
    AppendQuad(verts, inds,
               {halfW - eps, 0.0f, -halfD}, {halfW - eps, 0.0f, halfD}, {halfW - eps, trimH, halfD}, {halfW - eps, trimH, -halfD},
               {-1.0f, 0.0f, 0.0f}, trimCol);

    Material mat{ glm::vec3(1.0f), glm::vec3(0.3f), glm::vec3(0.2f), 16.0f };
    return Mesh(verts, inds, textures, mat);
}

inline Mesh CreateFallbackSphereMesh(float radius = 0.5f, int sectors = 20, int stacks = 14)
{
    std::vector<Vertex> verts;
    std::vector<unsigned int> inds;
    std::vector<Texture> textures;

    const float PI = 3.14159265359f;
    for (int i = 0; i <= stacks; ++i)
    {
        float stackAngle = PI * 0.5f - static_cast<float>(i) * (PI / static_cast<float>(stacks));
        float xy = radius * std::cos(stackAngle);
        float y = radius * std::sin(stackAngle);

        for (int j = 0; j <= sectors; ++j)
        {
            float sectorAngle = static_cast<float>(j) * (2.0f * PI / static_cast<float>(sectors));
            float x = xy * std::cos(sectorAngle);
            float z = xy * std::sin(sectorAngle);

            glm::vec3 pos(x, y, z);
            glm::vec3 nrm = glm::normalize(pos);
            glm::vec2 uv(static_cast<float>(j) / sectors, static_cast<float>(i) / stacks);
            glm::vec4 col = ((i + j) % 2 == 0)
                ? glm::vec4(0.95f, 0.35f, 0.15f, 1.0f)
                : glm::vec4(1.0f, 0.78f, 0.20f, 1.0f);

            verts.push_back(MakeColoredVertex(pos, nrm, col, uv));
        }
    }

    for (int i = 0; i < stacks; ++i)
    {
        int k1 = i * (sectors + 1);
        int k2 = k1 + sectors + 1;
        for (int j = 0; j < sectors; ++j, ++k1, ++k2)
        {
            if (i != 0)
            {
                inds.push_back(k1);
                inds.push_back(k2);
                inds.push_back(k1 + 1);
            }
            if (i != (stacks - 1))
            {
                inds.push_back(k1 + 1);
                inds.push_back(k2);
                inds.push_back(k2 + 1);
            }
        }
    }

    Material mat{ glm::vec3(1.0f), glm::vec3(0.5f), glm::vec3(0.2f), 32.0f };
    return Mesh(verts, inds, textures, mat);
}

#endif

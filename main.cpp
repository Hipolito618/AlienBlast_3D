#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#endif

#include "glad/glad.h"
#include "GLFW/glfw3.h"

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "Shader.h"
#include "Camera.h"
#include "Model.h"
#include "AABB.h"
#include "SceneGeometry.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

// ============================================================
// Constantes globales del juego y física
// ============================================================
constexpr float gravedad = -9.81f;
constexpr float playerEyeHeight = 1.65f;
constexpr float PLAYER_HALF_WIDTH = 0.28f;

// Sala cerrada de 10x10 unidades y 4.0 unidades de altura
constexpr float ROOM_HALF_W = 5.0f;
constexpr float ROOM_HEIGHT = 4.0f;
constexpr float ROOM_HALF_D = 5.0f;

constexpr float TARGET_MAIN_MACHINE_HEIGHT = 2.4f;
constexpr float TARGET_GEN_MACHINE_HEIGHT = 2.0f;
constexpr float TARGET_UFO_WIDTH = 0.25f;
constexpr float BALL_DIAMETER = 0.13f;
constexpr float BALL_RADIUS = BALL_DIAMETER * 0.5f;

constexpr float MAIN_MACHINE_Z = -2.2f;

constexpr float MIN_THROW_FORCE = 6.0f;
constexpr float MAX_THROW_FORCE = 14.0f;
constexpr float CHARGE_RATE = 8.0f; // ~1.0s para carga máxima
constexpr float THROW_ARC_Y = 1.65f;

// ============================================================
// Estructuras de entidades del juego
// ============================================================
enum class BallState {
    ON_TRAY,
    HELD,
    THROWN
};

struct Ball {
    glm::vec3 homePos{0.0f};
    glm::vec3 pos{0.0f};
    glm::vec3 vel{0.0f};
    glm::vec3 rotAxis{1.0f, 0.0f, 0.0f};
    float rotAngle = 0.0f;
    BallState state = BallState::ON_TRAY;
    float flightTimer = 0.0f;
    float groundTimer = 0.0f;
    bool touchedFloor = false;
};

struct TargetUFO {
    glm::vec3 homePos{0.0f};
    glm::vec3 pos{0.0f};
    glm::vec3 vel{0.0f};
    glm::vec3 rot{0.0f};
    glm::vec3 rotVel{0.0f};
    float idlePhase = 0.0f;
    bool knockedDown = false;
    bool settled = false;
};

struct DecorativeMachine {
    glm::vec3 pos{0.0f};
    float rotYDeg = 0.0f;
    glm::vec3 tint{1.0f};
    glm::mat4 transform{1.0f};
};

// ============================================================
// Renderizador HUD 2D mínimo (mira y barra de fuerza)
// ============================================================
class SimpleHud {
public:
    unsigned int program = 0;
    unsigned int vao = 0;
    unsigned int vbo = 0;

    void Init()
    {
        const char* vsSrc = R"(#version 330 core
layout (location = 0) in vec2 aPos;
void main() {
    gl_Position = vec4(aPos, 0.0, 1.0);
})";
        const char* fsSrc = R"(#version 330 core
out vec4 FragColor;
uniform vec4 hudColor;
void main() {
    FragColor = hudColor;
})";
        unsigned int vs = glCreateShader(GL_VERTEX_SHADER);
        glShaderSource(vs, 1, &vsSrc, nullptr);
        glCompileShader(vs);

        unsigned int fs = glCreateShader(GL_FRAGMENT_SHADER);
        glShaderSource(fs, 1, &fsSrc, nullptr);
        glCompileShader(fs);

        program = glCreateProgram();
        glAttachShader(program, vs);
        glAttachShader(program, fs);
        glLinkProgram(program);
        glDeleteShader(vs);
        glDeleteShader(fs);

        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &vbo);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, sizeof(float) * 12, nullptr, GL_DYNAMIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
        glBindVertexArray(0);
    }

    void DrawRectNDC(float x0, float y0, float x1, float y1, const glm::vec4& color) const
    {
        float verts[12] = {
            x0, y0,  x1, y0,  x1, y1,
            x0, y0,  x1, y1,  x0, y1
        };
        glUseProgram(program);
        glUniform4fv(glGetUniformLocation(program, "hudColor"), 1, &color[0]);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(verts), verts);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        glBindVertexArray(0);
    }

    void Render(unsigned int winW, unsigned int winH, bool canGrab, bool holdingBall, bool charging, float forceRatio) const
    {
        if (winW == 0 || winH == 0) return;
        float aspect = static_cast<float>(winW) / static_cast<float>(winH);

        glDisable(GL_DEPTH_TEST);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

        // Mira central
        glm::vec4 crossCol = holdingBall
            ? glm::vec4(1.0f, 0.90f, 0.25f, 0.90f)
            : (canGrab ? glm::vec4(0.25f, 1.0f, 0.55f, 0.95f) : glm::vec4(1.0f, 1.0f, 1.0f, 0.75f));

        float armY = 0.022f;
        float armX = armY / aspect;
        float thickY = 0.004f;
        float thickX = thickY / aspect;

        DrawRectNDC(-armX, -thickY, armX, thickY, crossCol);
        DrawRectNDC(-thickX, -armY, thickX, armY, crossCol);

        // Barra de fuerza cuando se mantiene presionado el disparo
        if (holdingBall && charging)
        {
            float barHalfW = 0.24f;
            float barY0 = -0.86f;
            float barY1 = -0.80f;
            DrawRectNDC(-barHalfW - 0.008f, barY0 - 0.01f, barHalfW + 0.008f, barY1 + 0.01f, glm::vec4(0.05f, 0.05f, 0.10f, 0.85f));
            float fillX = -barHalfW + (barHalfW * 2.0f) * glm::clamp(forceRatio, 0.0f, 1.0f);
            glm::vec4 fillCol = glm::mix(glm::vec4(0.2f, 0.95f, 0.35f, 0.95f),
                                         glm::vec4(1.0f, 0.22f, 0.15f, 0.95f),
                                         glm::clamp(forceRatio, 0.0f, 1.0f));
            DrawRectNDC(-barHalfW, barY0, fillX, barY1, fillCol);
        }

        glDisable(GL_BLEND);
        glEnable(GL_DEPTH_TEST);
    }

    void Cleanup()
    {
        if (vbo) glDeleteBuffers(1, &vbo);
        if (vao) glDeleteVertexArrays(1, &vao);
        if (program) glDeleteProgram(program);
        vbo = vao = program = 0;
    }
};

// ============================================================
// Estado global de ventana, cámara y juego
// ============================================================
unsigned int windowWidth = 1280;
unsigned int windowHeight = 720;

Camera camera(glm::vec3(0.0f, playerEyeHeight, 0.25f), glm::vec3(0.0f, 1.0f, 0.0f), -90.0f, -4.0f);
float lastMouseX = 1280.0f * 0.5f;
float lastMouseY = 720.0f * 0.5f;
bool firstMouse = true;

float deltaTime = 0.0f;
float lastFrameTime = 0.0f;

// Modelos cargados desde Modelos/
std::unique_ptr<Model> modelMainMachine;
std::unique_ptr<Model> modelRoofShip;
std::unique_ptr<Model> modelTargetUfo;
std::unique_ptr<Model> modelGenericMachine;
std::unique_ptr<Model> modelBall;
std::unique_ptr<Mesh> fallbackBallMesh;
std::unique_ptr<Mesh> roomMesh;

// Bounding boxes locales y factores de escala normalizados
AABB mainMachineLocalBox{};
AABB roofShipLocalBox{};
AABB targetUfoLocalBox{};
AABB genericMachineLocalBox{};
AABB ballLocalBox{};

float mainMachineScale = 1.0f;
float genMachineScale = 1.0f;
float roofShipScale = 1.0f;
float ufoScale = 1.0f;
float ballScale = 1.0f;

// Geometría calculada en mundo para máquina, repisas y cabina
glm::mat4 mainMachineTransform{1.0f};
AABB mainMachineWorldBox{};
glm::vec3 roofShipWorldBasePos{0.0f};
glm::vec3 roofShipLocalCenter{0.0f};
std::vector<AABB> shelfWorldBoxes;
float trayTopWorldY = 0.71f;
float trayCenterWorldZ = -2.0f;
float cabinetFloorWorldY = 0.74f;
float cabinetBackWorldZ = -3.35f;
float cabinetInnerHalfW = 0.40f;
AABB cabinetBackWallBox{};

std::vector<DecorativeMachine> decorativeMachines;
std::vector<AABB> playerColliders;
std::vector<AABB> ballColliders;
AABB trayGrabBox{};

// Estado de juego
std::vector<Ball> balls;
std::vector<TargetUFO> ufos;
int totalObjetivos = 9;
int objetivosDerribados = 0;
bool juegoGanado = false;
float naveTechoAngle = 0.0f;

int heldBallIndex = -1;
bool isChargingThrow = false;
float currentThrowForce = MIN_THROW_FORCE;
bool suppressChargeUntilRelease = false;
bool isPaused = false;

// Control de flancos de entrada
bool prevLeftMouseDown = false;
bool prevSpaceDown = false;
bool prevEDown = false;
bool prevRDown = false;
bool prevEscDown = false;

// ============================================================
// Utilidades de strings, texturas y carga de modelos
// ============================================================
std::string ToLowerStr(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

void EnsureModelTextures(Model& model, const std::string& preferredPng = "")
{
    std::vector<std::string> pngCandidates;
    if (!model.directory.empty() && fs::exists(model.directory))
    {
        for (const auto& entry : fs::directory_iterator(model.directory))
        {
            if (entry.is_regular_file())
            {
                std::string ext = ToLowerStr(entry.path().extension().string());
                if (ext == ".png" || ext == ".jpg" || ext == ".jpeg")
                {
                    pngCandidates.push_back(entry.path().filename().string());
                }
            }
        }
        std::sort(pngCandidates.begin(), pngCandidates.end());
    }

    std::string chosenFile;
    if (!preferredPng.empty())
    {
        for (const std::string& cand : pngCandidates)
        {
            if (ToLowerStr(cand) == ToLowerStr(preferredPng))
            {
                chosenFile = cand;
                break;
            }
        }
    }
    if (chosenFile.empty() && !pngCandidates.empty())
    {
        chosenFile = pngCandidates.front();
    }

    unsigned int fallbackTexId = 0;
    for (Mesh& mesh : model.meshes)
    {
        for (Texture& tex : mesh.textures)
        {
            if (tex.id == 0 && tex.type == "texture_diffuse" && !chosenFile.empty())
            {
                if (fallbackTexId == 0)
                {
                    fallbackTexId = TextureFromFile(chosenFile.c_str(), model.directory, false);
                    if (fallbackTexId != 0)
                    {
                        std::cout << "  -> Textura fallback aplicada: " << model.directory << "/" << chosenFile << "\n";
                    }
                }
                tex.id = fallbackTexId;
            }
        }
    }
}

void FilterRoofShipMeshes(Model& roofModel)
{
    bool hasUpper = false;
    bool hasLower = false;
    for (const Mesh& m : roofModel.meshes)
    {
        AABB mb = GenerateBoundingBox(m);
        if (mb.min.y >= 1.9f) hasUpper = true;
        if (mb.min.y < 1.9f) hasLower = true;
    }
    if (hasUpper && hasLower)
    {
        std::vector<Mesh> onlyShip;
        for (const Mesh& m : roofModel.meshes)
        {
            AABB mb = GenerateBoundingBox(m);
            if (mb.min.y >= 1.9f)
            {
                onlyShip.push_back(m);
            }
        }
        roofModel.meshes = std::move(onlyShip);
    }
}

bool LoadAllModelsFromDirectory(const std::string& rootDir)
{
    if (!fs::exists(rootDir))
    {
        std::cerr << "ERROR: No existe la carpeta " << rootDir << "\n";
        return false;
    }

    std::vector<fs::path> objPaths;
    for (const auto& entry : fs::recursive_directory_iterator(rootDir))
    {
        if (entry.is_regular_file() && ToLowerStr(entry.path().extension().string()) == ".obj")
        {
            objPaths.push_back(entry.path());
        }
    }
    std::sort(objPaths.begin(), objPaths.end());

    std::cout << "=== Escaneando modelos .obj en '" << rootDir << "' ===\n";
    for (const fs::path& p : objPaths)
    {
        std::string objPath = p.generic_string();
        std::string lowerName = ToLowerStr(p.filename().string());
        std::cout << "Cargando: " << objPath << "\n";

        if (lowerName.find("maquina_principal") != std::string::npos)
        {
            modelMainMachine = std::make_unique<Model>(objPath);
            EnsureModelTextures(*modelMainMachine, "texture_Maquina_principal.png");
            mainMachineLocalBox = GenerateBoundingBox(*modelMainMachine);
            PrintModelBoundingBox("Maquina Principal (" + p.filename().string() + ")", mainMachineLocalBox);
        }
        else if (lowerName.find("nave_techo") != std::string::npos)
        {
            modelRoofShip = std::make_unique<Model>(objPath);
            EnsureModelTextures(*modelRoofShip, "Nave_Techo_Texture.png");
            FilterRoofShipMeshes(*modelRoofShip);
            roofShipLocalBox = GenerateBoundingBox(*modelRoofShip);
            PrintModelBoundingBox("Nave Nodriza Techo (" + p.filename().string() + ")", roofShipLocalBox);
        }
        else if (lowerName.find("nave_objetivo") != std::string::npos)
        {
            modelTargetUfo = std::make_unique<Model>(objPath);
            EnsureModelTextures(*modelTargetUfo, "Nave_Objetivo_texture.png");
            targetUfoLocalBox = GenerateBoundingBox(*modelTargetUfo);
            PrintModelBoundingBox("UFO Objetivo (" + p.filename().string() + ")", targetUfoLocalBox);
        }
        else if (lowerName.find("maquina_generica") != std::string::npos)
        {
            modelGenericMachine = std::make_unique<Model>(objPath);
            EnsureModelTextures(*modelGenericMachine, "Maquina_Generica_texture.png");
            genericMachineLocalBox = GenerateBoundingBox(*modelGenericMachine);
            PrintModelBoundingBox("Maquina Arcade Decorativa (" + p.filename().string() + ")", genericMachineLocalBox);
        }
        else if (lowerName.find("pelota") != std::string::npos)
        {
            modelBall = std::make_unique<Model>(objPath);
            EnsureModelTextures(*modelBall, "Pelota_texture.png");
            ballLocalBox = GenerateBoundingBox(*modelBall);
            PrintModelBoundingBox("Pelota (" + p.filename().string() + ")", ballLocalBox);
        }
    }

    if (!modelBall)
    {
        std::cout << "No se encontro .obj de pelota; generando esfera procedural.\n";
        fallbackBallMesh = std::make_unique<Mesh>(CreateFallbackSphereMesh(0.5f, 20, 14));
        ballLocalBox = GenerateBoundingBox(*fallbackBallMesh);
        PrintModelBoundingBox("Pelota Procedural (Esfera)", ballLocalBox);
    }

    return modelMainMachine && modelRoofShip && modelTargetUfo && modelGenericMachine;
}

// ============================================================
// Construcción del escenario, normalización de escalas y colisionadores
// ============================================================
void UpdateWindowTitle(GLFWwindow* window)
{
    if (isPaused)
    {
        glfwSetWindowTitle(window, "PAUSE");
        return;
    }

    std::ostringstream oss;
    if (juegoGanado)
    {
        oss << "Alien Blast 3D - VICTORIA! UFOs: " << objetivosDerribados << "/" << totalObjetivos
            << " | Presiona R para reiniciar";
    }
    else if (heldBallIndex >= 0 && isChargingThrow)
    {
        oss << "Alien Blast 3D | UFOs: " << objetivosDerribados << "/" << totalObjetivos
            << " | Fuerza: " << std::fixed << std::setprecision(1) << currentThrowForce
            << " (" << static_cast<int>(MIN_THROW_FORCE) << "-" << static_cast<int>(MAX_THROW_FORCE) << ")";
    }
    else if (heldBallIndex >= 0)
    {
        oss << "Alien Blast 3D | UFOs: " << objetivosDerribados << "/" << totalObjetivos
            << " | Pelota lista (Manten Clic Izq / Espacio para lanzar)";
    }
    else
    {
        oss << "Alien Blast 3D | UFOs: " << objetivosDerribados << "/" << totalObjetivos
            << " | Apunta a la bandeja y presiona E o Clic Izq para agarrar";
    }
    glfwSetWindowTitle(window, oss.str().c_str());
}

void BuildSceneAndColliders()
{
    playerColliders.clear();
    ballColliders.clear();
    decorativeMachines.clear();
    shelfWorldBoxes.clear();

    // 1. Calcular factores de escala normalizados a partir del Bounding Box real de cada modelo
    float maquinaHeight = std::max(0.001f, mainMachineLocalBox.Size().y);
    mainMachineScale = TARGET_MAIN_MACHINE_HEIGHT / maquinaHeight;
    float mainMachineOffsetY = -mainMachineLocalBox.min.y * mainMachineScale;

    float genHeight = std::max(0.001f, genericMachineLocalBox.Size().y);
    genMachineScale = TARGET_GEN_MACHINE_HEIGHT / genHeight;
    float genOffsetY = -genericMachineLocalBox.min.y * genMachineScale;

    float ufoWidth = std::max(0.001f, targetUfoLocalBox.Size().x);
    ufoScale = TARGET_UFO_WIDTH / ufoWidth;

    float ballWidth = std::max(0.001f, ballLocalBox.Size().x);
    ballScale = BALL_DIAMETER / ballWidth;

    // Sala cerrada 10x10x4
    roomMesh = std::make_unique<Mesh>(CreateArcadeRoomMesh(ROOM_HALF_W, ROOM_HEIGHT, ROOM_HALF_D));

    // Colisionadores de las 4 paredes, piso y techo
    AABB wallNorth{ {-ROOM_HALF_W - 1.0f, 0.0f, -ROOM_HALF_D - 1.0f}, {ROOM_HALF_W + 1.0f, ROOM_HEIGHT, -ROOM_HALF_D} };
    AABB wallSouth{ {-ROOM_HALF_W - 1.0f, 0.0f, ROOM_HALF_D}, {ROOM_HALF_W + 1.0f, ROOM_HEIGHT, ROOM_HALF_D + 1.0f} };
    AABB wallWest{  {-ROOM_HALF_W - 1.0f, 0.0f, -ROOM_HALF_D - 1.0f}, {-ROOM_HALF_W, ROOM_HEIGHT, ROOM_HALF_D + 1.0f} };
    AABB wallEast{  {ROOM_HALF_W, 0.0f, -ROOM_HALF_D - 1.0f}, {ROOM_HALF_W + 1.0f, ROOM_HEIGHT, ROOM_HALF_D + 1.0f} };
    AABB floorBox{  {-ROOM_HALF_W - 1.0f, -1.0f, -ROOM_HALF_D - 1.0f}, {ROOM_HALF_W + 1.0f, 0.0f, ROOM_HALF_D + 1.0f} };
    AABB ceilBox{   {-ROOM_HALF_W - 1.0f, ROOM_HEIGHT, -ROOM_HALF_D - 1.0f}, {ROOM_HALF_W + 1.0f, ROOM_HEIGHT + 1.0f, ROOM_HALF_D + 1.0f} };

    playerColliders.push_back(wallNorth);
    playerColliders.push_back(wallSouth);
    playerColliders.push_back(wallWest);
    playerColliders.push_back(wallEast);

    ballColliders.push_back(wallNorth);
    ballColliders.push_back(wallSouth);
    ballColliders.push_back(wallWest);
    ballColliders.push_back(wallEast);
    ballColliders.push_back(floorBox);
    ballColliders.push_back(ceilBox);

    // 2. Transformación de la máquina principal apoyada exactamente en y = 0.0f
    mainMachineTransform = glm::mat4(1.0f);
    mainMachineTransform = glm::translate(mainMachineTransform, glm::vec3(0.0f, mainMachineOffsetY, MAIN_MACHINE_Z));
    mainMachineTransform = glm::scale(mainMachineTransform, glm::vec3(mainMachineScale));
    mainMachineTransform = glm::rotate(mainMachineTransform, glm::radians(180.0f), glm::vec3(0.0f, 1.0f, 0.0f));

    mainMachineWorldBox = TransformAABB(mainMachineLocalBox, mainMachineTransform);

    // Sub-mallas de la máquina principal: detectar repisas y bandeja (sin agregar mallas enteras al colisionador)
    std::vector<AABB> detectedShelves;
    float bestTrayArea = 0.0f;
    float bestCabinetFloorY = mainMachineWorldBox.min.y + mainMachineWorldBox.Size().y * 0.30f;

    for (const Mesh& m : modelMainMachine->meshes)
    {
        AABB subLocal = GenerateBoundingBox(m);
        AABB subWorld = TransformAABB(subLocal, mainMachineTransform);

        glm::vec3 sz = subWorld.Size();
        float relMinY = (subWorld.min.y - mainMachineWorldBox.min.y) / mainMachineWorldBox.Size().y;
        float relMaxY = (subWorld.max.y - mainMachineWorldBox.min.y) / mainMachineWorldBox.Size().y;

        // Repisas horizontales dentro de la cabina (anchas, delgadas en Y y ubicadas en la mitad superior)
        if (sz.x > mainMachineWorldBox.Size().x * 0.75f &&
            sz.y < 0.08f &&
            sz.z < mainMachineWorldBox.Size().z * 0.30f &&
            relMinY > 0.40f && relMaxY < 0.90f)
        {
            detectedShelves.push_back(subWorld);
        }

        // Piso interno de la cabina (ancho y profundo en la parte trasera)
        if (sz.x > mainMachineWorldBox.Size().x * 0.75f &&
            sz.y < 0.08f &&
            sz.z > mainMachineWorldBox.Size().z * 0.40f &&
            relMaxY > 0.28f && relMaxY < 0.38f)
        {
            bestCabinetFloorY = subWorld.max.y;
        }

        // Bandeja frontal plana del mostrador (cerca del frente max.z de la máquina)
        if (sz.x > mainMachineWorldBox.Size().x * 0.75f &&
            sz.y < 0.12f &&
            subWorld.max.z >= mainMachineWorldBox.max.z - 0.05f &&
            relMaxY > 0.25f && relMaxY < 0.35f)
        {
            float area = sz.x * sz.z;
            if (area > bestTrayArea)
            {
                bestTrayArea = area;
                trayTopWorldY = subWorld.max.y;
                // Zona abierta frontal de la bandeja (delante del escalón trasero de la bandeja)
                trayCenterWorldZ = mainMachineWorldBox.max.z - sz.z * 0.26f;
            }
        }
    }

    // Ordenar repisas de inferior a superior; respaldo proporcional si alguna no se detectara
    std::sort(detectedShelves.begin(), detectedShelves.end(),
              [](const AABB& a, const AABB& b) { return a.max.y < b.max.y; });
    if (detectedShelves.size() == 3)
    {
        shelfWorldBoxes = detectedShelves;
    }
    else
    {
        float wH = mainMachineWorldBox.Size().y;
        float wW = mainMachineWorldBox.Size().x;
        float cx = mainMachineWorldBox.Center().x;
        float shelfZ0 = mainMachineWorldBox.min.z + mainMachineWorldBox.Size().z * 0.06f;
        float shelfZ1 = mainMachineWorldBox.min.z + mainMachineWorldBox.Size().z * 0.20f;
        const float ratios[3] = { 0.513f, 0.660f, 0.807f };
        for (float r : ratios)
        {
            float yTop = mainMachineWorldBox.min.y + wH * r;
            shelfWorldBoxes.push_back(AABB{
                {cx - wW * 0.45f, yTop - 0.035f, shelfZ0},
                {cx + wW * 0.45f, yTop,          shelfZ1}
            });
        }
    }

    cabinetFloorWorldY = bestCabinetFloorY;
    cabinetBackWorldZ = mainMachineWorldBox.min.z + 0.04f;
    cabinetInnerHalfW = mainMachineWorldBox.Size().x * 0.44f;

    // Colisionadores AABB separados SOLO para las partes sólidas de la máquina principal
    // (dejando el hueco frontal de la cabina completamente abierto para el paso de pelotas)
    // 1) Base / mostrador inferior desde el piso hasta la altura de la bandeja frontal
    ballColliders.push_back(TransformAABB(
        AABB{ {-0.3750f, -0.0062f, -0.3750f}, {0.3750f, 0.6250f, 0.3750f} },
        mainMachineTransform));
    // 2) Base inferior interna de la cabina (hasta el piso de la cabina)
    ballColliders.push_back(TransformAABB(
        AABB{ {-0.3750f, -0.0062f, 0.3750f}, {0.3750f, 0.6531f, 1.1250f} },
        mainMachineTransform));
    // 3) Bordes laterales de la bandeja frontal
    ballColliders.push_back(TransformAABB(
        AABB{ {-0.3750f, 0.6250f, -0.1875f}, {-0.3625f, 0.8125f, 0.3750f} },
        mainMachineTransform));
    ballColliders.push_back(TransformAABB(
        AABB{ { 0.3625f, 0.6250f, -0.1875f}, { 0.3750f, 0.8125f, 0.3750f} },
        mainMachineTransform));
    // 4) Pared trasera del fondo de la cabina (detrás de los UFOs)
    cabinetBackWallBox = TransformAABB(
        AABB{ {-0.3906f, -0.0062f, 1.1094f}, {0.3906f, 2.1187f, 1.1800f} },
        mainMachineTransform);
    ballColliders.push_back(cabinetBackWallBox);
    // 5) Paredes laterales izquierda y derecha de la cabina
    ballColliders.push_back(TransformAABB(
        AABB{ {-0.3906f, -0.0062f, 0.3750f}, {-0.3594f, 2.1187f, 1.1250f} },
        mainMachineTransform));
    ballColliders.push_back(TransformAABB(
        AABB{ { 0.3594f, -0.0062f, 0.3750f}, { 0.3906f, 2.1187f, 1.1250f} },
        mainMachineTransform));
    // 6) Techo de la cabina
    ballColliders.push_back(TransformAABB(
        AABB{ {-0.3906f, 2.0900f, 0.3750f}, {0.3906f, 2.1600f, 1.1406f} },
        mainMachineTransform));
    // 7) Las 3 repisas horizontales delgadas (solo el grosor de cada estante)
    for (const AABB& shelfBox : shelfWorldBoxes)
    {
        ballColliders.push_back(shelfBox);
    }

    // Zona de agarre de la bandeja frontal
    trayGrabBox = AABB{
        {-mainMachineWorldBox.Size().x * 0.52f, trayTopWorldY - 0.12f, trayCenterWorldZ - 0.45f},
        { mainMachineWorldBox.Size().x * 0.52f, trayTopWorldY + 0.45f, trayCenterWorldZ + 0.45f}
    };

    // 3. Nave nodriza escalada proporcionalmente al ancho del techo de la máquina principal
    float desiredRoofShipWidth = mainMachineWorldBox.Size().x * 1.12f;
    roofShipScale = desiredRoofShipWidth / std::max(0.001f, roofShipLocalBox.Size().x);
    roofShipLocalCenter = roofShipLocalBox.Center();

    // Alinear su base justo encima del techo de la cabina (parte trasera superior de la máquina)
    float cabinetRoofCenterZ = mainMachineWorldBox.min.z + mainMachineWorldBox.Size().z * 0.25f;
    float shipBottomY = mainMachineWorldBox.max.y - 0.03f;
    roofShipWorldBasePos = glm::vec3(
        0.0f,
        shipBottomY - roofShipLocalBox.min.y * roofShipScale,
        cabinetRoofCenterZ
    );

    // 4. Máquinas arcade decorativas en 2 filas laterales formando un pasillo abierto
    const glm::vec3 palette[3] = {
        glm::vec3(0.35f, 0.60f, 1.00f), // Azul
        glm::vec3(1.00f, 0.30f, 0.35f), // Rojo
        glm::vec3(0.75f, 0.35f, 1.00f)  // Morado
    };

    auto addDecorativeMachine = [&](const glm::vec3& pos, float rotYDeg, int colorIdx) {
        DecorativeMachine mac;
        mac.pos = pos;
        mac.rotYDeg = rotYDeg;
        mac.tint = palette[colorIdx % 3];
        mac.transform = glm::translate(glm::mat4(1.0f), mac.pos);
        mac.transform = glm::scale(mac.transform, glm::vec3(genMachineScale));
        mac.transform = glm::rotate(mac.transform, glm::radians(mac.rotYDeg), glm::vec3(0.0f, 1.0f, 0.0f));
        decorativeMachines.push_back(mac);

        AABB box = TransformAABB(genericMachineLocalBox, mac.transform);
        ballColliders.push_back(box);
    };

    // 6 máquinas por lado (5 originales + 1 adicional al final de cada fila) con su espaciado original
    const float sideInnerX = 2.15f;
    const float zPositions[6] = { -1.35f, -0.25f, 0.85f, 1.95f, 3.05f, 4.15f };
    for (int i = 0; i < 6; ++i)
    {
        addDecorativeMachine(glm::vec3(-sideInnerX, genOffsetY, zPositions[i]), -90.0f, i);
        addDecorativeMachine(glm::vec3( sideInnerX, genOffsetY, zPositions[i]),  90.0f, i + 1);
    }

    // 2 máquinas decorativas flanqueando la máquina principal en la misma línea Z de fondo, mirando hacia +Z
    const float genWidth = genericMachineLocalBox.Size().x * genMachineScale;
    const float genHalfW = genWidth * 0.5f;
    const float genDepth = genericMachineLocalBox.Size().z * genMachineScale;
    const float flankGap = 0.60f; // Separación simétrica (0.5f - 0.7f) respecto a la máquina principal
    const float flankPosZ = mainMachineWorldBox.min.z + genDepth + 1.0f; // Trasera alineada con el fondo de la principal

    auto addFlankingMachine = [&](float posX, int colorIdx) -> AABB {
        DecorativeMachine mac;
        mac.pos = glm::vec3(posX, genOffsetY, flankPosZ);
        mac.rotYDeg = 180.0f;
        mac.tint = palette[colorIdx % 3];
        mac.transform = glm::translate(glm::mat4(1.0f), mac.pos);
        mac.transform = glm::scale(mac.transform, glm::vec3(genMachineScale));
        mac.transform = glm::rotate(mac.transform, glm::radians(mac.rotYDeg), glm::vec3(0.0f, 1.0f, 0.0f));
        decorativeMachines.push_back(mac);

        AABB box = TransformAABB(genericMachineLocalBox, mac.transform);
        ballColliders.push_back(box);
        return box;
    };

    AABB leftFlankBox  = addFlankingMachine(mainMachineWorldBox.min.x - flankGap - genHalfW, 0); // Azul a la izquierda
    AABB rightFlankBox = addFlankingMachine(mainMachineWorldBox.max.x + flankGap + genHalfW, 2); // Morado a la derecha

    // Barreras AABB continuas para el jugador (sin geometría visual nueva):
    // 1) Línea frontal continua (máquina principal + 2 máquinas laterales + huecos y esquinas hacia filas laterales)
    float frontMinZ = std::min({ mainMachineWorldBox.min.z, leftFlankBox.min.z, rightFlankBox.min.z });
    float frontMaxZ = std::max({ mainMachineWorldBox.max.z, leftFlankBox.max.z, rightFlankBox.max.z });
    playerColliders.push_back(AABB{
        { -sideInnerX, 0.0f, frontMinZ },
        {  sideInnerX, 3.0f, frontMaxZ }
    });

    // 2) Barreras laterales continuas cubriendo todas las máquinas y huecos de cada fila hasta la pared trasera
    playerColliders.push_back(AABB{ {-ROOM_HALF_W, 0.0f, frontMinZ}, {-sideInnerX,  3.0f, ROOM_HALF_D } });
    playerColliders.push_back(AABB{ { sideInnerX,  0.0f, frontMinZ}, { ROOM_HALF_W, 3.0f, ROOM_HALF_D } });

    // Imprimir en consola el resumen de escalas y dimensiones reales calculadas
    std::cout << std::fixed << std::setprecision(4)
              << "\n=== Resumen de Escalas Normalizadas y Posiciones ===\n"
              << "[Jugador] eyeHeight=" << playerEyeHeight
              << " | posInicial=(" << camera.Position.x << ", " << camera.Position.y << ", " << camera.Position.z << ")\n"
              << "[Sala] ancho=" << (ROOM_HALF_W * 2.0f) << ", largo=" << (ROOM_HALF_D * 2.0f) << ", altura=" << ROOM_HEIGHT << "\n"
              << "[Maquina Principal] scale=" << mainMachineScale
              << " | min=(" << mainMachineWorldBox.min.x << ", " << mainMachineWorldBox.min.y << ", " << mainMachineWorldBox.min.z << ")"
              << " | max=(" << mainMachineWorldBox.max.x << ", " << mainMachineWorldBox.max.y << ", " << mainMachineWorldBox.max.z << ")"
              << " | dim=(" << mainMachineWorldBox.Size().x << ", " << mainMachineWorldBox.Size().y << ", " << mainMachineWorldBox.Size().z << ")\n"
              << "[Maquinas Decorativas] scale=" << genMachineScale
              << " | altura=" << (genericMachineLocalBox.Size().y * genMachineScale)
              << " | baseY=" << genOffsetY << "\n"
              << "[Nave Nodriza Techo] scale=" << roofShipScale
              << " | ancho=" << (roofShipLocalBox.Size().x * roofShipScale)
              << " | baseY=" << shipBottomY << " | centroZ=" << cabinetRoofCenterZ << "\n"
              << "[Pelota] scale=" << ballScale << " | diametro=" << BALL_DIAMETER
              << " | bandejaTopY=" << trayTopWorldY << " | bandejaZ=" << trayCenterWorldZ << "\n"
              << "[Repisas Detectadas/Calculadas]\n";
    for (size_t i = 0; i < shelfWorldBoxes.size(); ++i)
    {
        const AABB& sb = shelfWorldBoxes[i];
        std::cout << "  Repisa " << i << ": topY=" << sb.max.y
                  << ", centerZ=" << sb.Center().z
                  << ", spanX=[" << sb.min.x << ", " << sb.max.x << "]\n";
    }
}

void ResetGameState(GLFWwindow* window)
{
    // 1. Inicializar 5 pelotas sobre la bandeja frontal de la máquina escalada
    balls.clear();
    const float ballY = trayTopWorldY + BALL_RADIUS;
    const float usableTrayHalfW = mainMachineWorldBox.Size().x * 0.32f;

    for (int i = 0; i < 5; ++i)
    {
        float t = (static_cast<float>(i) - 2.0f) / 2.0f; // -1.0 .. +1.0
        Ball b;
        b.homePos = glm::vec3(t * usableTrayHalfW, ballY, trayCenterWorldZ);
        b.pos = b.homePos;
        b.vel = glm::vec3(0.0f);
        b.state = BallState::ON_TRAY;
        b.flightTimer = 0.0f;
        b.groundTimer = 0.0f;
        b.touchedFloor = false;
        balls.push_back(b);
    }

    // 2. Inicializar 9 UFOs exactamente sobre las 3 repisas de la máquina escalada
    ufos.clear();
    const float ufoBottomOffset = -targetUfoLocalBox.min.y * ufoScale;
    const float ufoHalfW = (targetUfoLocalBox.Size().x * ufoScale) * 0.5f;

    for (size_t row = 0; row < shelfWorldBoxes.size(); ++row)
    {
        const AABB& sb = shelfWorldBoxes[row];
        float maxOffset = std::max(0.05f, (sb.Size().x * 0.5f) - ufoHalfW - 0.025f);
        const float colOffsets[3] = { -maxOffset, 0.0f, maxOffset };

        for (int col = 0; col < 3; ++col)
        {
            TargetUFO u;
            u.homePos = glm::vec3(sb.Center().x + colOffsets[col],
                                  sb.max.y + ufoBottomOffset,
                                  sb.Center().z);
            u.pos = u.homePos;
            u.vel = glm::vec3(0.0f);
            u.rot = glm::vec3(0.0f);
            u.rotVel = glm::vec3(0.0f);
            u.idlePhase = static_cast<float>(row * 3 + col) * 0.7f;
            u.knockedDown = false;
            u.settled = false;
            ufos.push_back(u);
        }
    }

    std::cout << std::fixed << std::setprecision(4) << "[UFOs Posiciones Calculadas] (ancho="
              << (targetUfoLocalBox.Size().x * ufoScale) << ", scale=" << ufoScale << ")\n";
    for (size_t i = 0; i < ufos.size(); ++i)
    {
        std::cout << "  UFO #" << (i + 1) << ": (" << ufos[i].homePos.x << ", "
                  << ufos[i].homePos.y << ", " << ufos[i].homePos.z << ")\n";
    }

    totalObjetivos = static_cast<int>(ufos.size());
    objetivosDerribados = 0;
    juegoGanado = false;
    naveTechoAngle = 0.0f;
    if (modelRoofShip)
    {
        modelRoofShip->SetTintColor(glm::vec3(1.0f, 1.0f, 1.0f));
    }

    heldBallIndex = -1;
    isChargingThrow = false;
    currentThrowForce = MIN_THROW_FORCE;
    suppressChargeUntilRelease = false;

    UpdateWindowTitle(window);
    std::cout << "[Juego] Partida lista/reiniciada. Objetivos activos: " << totalObjetivos << "\n";
}

// ============================================================
// Utilidades de colisión, agarre y física
// ============================================================
bool RayIntersectsAABB(const glm::vec3& origin, const glm::vec3& dir, const AABB& box, float maxDist)
{
    float tmin = 0.0f;
    float tmax = maxDist;
    for (int axis = 0; axis < 3; ++axis)
    {
        if (std::abs(dir[axis]) < 1e-6f)
        {
            if (origin[axis] < box.min[axis] || origin[axis] > box.max[axis])
                return false;
        }
        else
        {
            float invD = 1.0f / dir[axis];
            float t1 = (box.min[axis] - origin[axis]) * invD;
            float t2 = (box.max[axis] - origin[axis]) * invD;
            if (t1 > t2) std::swap(t1, t2);
            tmin = std::max(tmin, t1);
            tmax = std::min(tmax, t2);
            if (tmin > tmax) return false;
        }
    }
    return true;
}

int FindGrabbableBallIndex()
{
    if (heldBallIndex >= 0) return -1;

    bool aimingTray = RayIntersectsAABB(camera.Position, camera.Front, trayGrabBox, 3.8f);
    int bestIdx = -1;
    float bestScore = -1.0f;

    for (size_t i = 0; i < balls.size(); ++i)
    {
        if (balls[i].state != BallState::ON_TRAY) continue;
        glm::vec3 toBall = balls[i].pos - camera.Position;
        float dist = glm::length(toBall);
        if (dist > 3.2f || dist < 0.05f) continue;

        float align = glm::dot(toBall / dist, camera.Front);
        if (align > 0.72f || (aimingTray && dist < 3.0f && align > 0.45f))
        {
            float score = align * 2.0f - dist * 0.25f;
            if (score > bestScore)
            {
                bestScore = score;
                bestIdx = static_cast<int>(i);
            }
        }
    }
    return bestIdx;
}

AABB GetUfoWorldAABB(const TargetUFO& u)
{
    glm::vec3 halfExt = targetUfoLocalBox.HalfExtents() * ufoScale;
    glm::vec3 localCtr = targetUfoLocalBox.Center() * ufoScale;
    glm::vec3 worldCtr = u.pos + localCtr;
    return AABB{ worldCtr - halfExt, worldCtr + halfExt };
}

void ResolvePlayerHorizontalMove(const glm::vec3& deltaMove)
{
    auto makePlayerBox = [](const glm::vec3& p) {
        return AABB{
            glm::vec3(p.x - PLAYER_HALF_WIDTH, 0.05f, p.z - PLAYER_HALF_WIDTH),
            glm::vec3(p.x + PLAYER_HALF_WIDTH, playerEyeHeight + 0.12f, p.z + PLAYER_HALF_WIDTH)
        };
    };

    // Resolver eje X
    glm::vec3 candidateX = camera.Position;
    candidateX.x += deltaMove.x;
    AABB boxX = makePlayerBox(candidateX);
    bool hitX = false;
    for (const AABB& c : playerColliders)
    {
        if (AABBIntersect(boxX, c))
        {
            hitX = true;
            break;
        }
    }
    if (!hitX) camera.Position.x = candidateX.x;

    // Resolver eje Z
    glm::vec3 candidateZ = camera.Position;
    candidateZ.z += deltaMove.z;
    AABB boxZ = makePlayerBox(candidateZ);
    bool hitZ = false;
    for (const AABB& c : playerColliders)
    {
        if (AABBIntersect(boxZ, c))
        {
            hitZ = true;
            break;
        }
    }
    if (!hitZ) camera.Position.z = candidateZ.z;

    // Altura fija de ojos sobre el piso (y = 0.0f)
    camera.Position.y = playerEyeHeight;
}

void UpdatePhysics(float dt, GLFWwindow* window)
{
    // 1. Actualizar pelota sostenida frente a la cámara
    if (heldBallIndex >= 0 && heldBallIndex < static_cast<int>(balls.size()))
    {
        Ball& hb = balls[heldBallIndex];
        hb.pos = camera.Position + camera.Front * 0.50f + camera.Right * 0.18f - camera.Up * 0.13f;
    }

    // 2. Actualizar pelotas lanzadas con sub-steps para evitar túneles en repisas
    const int subSteps = 4;
    float subDt = dt / static_cast<float>(subSteps);
    bool titleNeedsRefresh = false;

    for (size_t bi = 0; bi < balls.size(); ++bi)
    {
        Ball& b = balls[bi];
        if (b.state != BallState::THROWN) continue;

        b.flightTimer += dt;
        if (b.touchedFloor) b.groundTimer += dt;

        for (int step = 0; step < subSteps; ++step)
        {
            b.vel.y += gravedad * subDt;
            b.pos += b.vel * subDt;

            float speed = glm::length(b.vel);
            if (speed > 0.05f)
            {
                b.rotAngle += speed * 140.0f * subDt;
            }

            // Colisión contra obstáculos estáticos (piso, paredes, tablero, repisas, máquinas)
            AABB ballBox{ b.pos - glm::vec3(BALL_RADIUS), b.pos + glm::vec3(BALL_RADIUS) };
            for (const AABB& col : ballColliders)
            {
                if (!AABBIntersect(ballBox, col)) continue;

                float penLeft   = ballBox.max.x - col.min.x;
                float penRight  = col.max.x - ballBox.min.x;
                float penBottom = ballBox.max.y - col.min.y;
                float penTop    = col.max.y - ballBox.min.y;
                float penBack   = ballBox.max.z - col.min.z;
                float penFront  = col.max.z - ballBox.min.z;

                float minPen = std::min({penLeft, penRight, penBottom, penTop, penBack, penFront});
                const float restitution = 0.52f;

                if (minPen == penLeft)
                {
                    b.pos.x -= penLeft;
                    b.vel.x = -std::abs(b.vel.x) * restitution;
                }
                else if (minPen == penRight)
                {
                    b.pos.x += penRight;
                    b.vel.x = std::abs(b.vel.x) * restitution;
                }
                else if (minPen == penBottom)
                {
                    b.pos.y -= penBottom;
                    b.vel.y = -std::abs(b.vel.y) * restitution;
                }
                else if (minPen == penTop)
                {
                    b.pos.y += penTop;
                    b.vel.y = std::abs(b.vel.y) * restitution;
                    b.vel.x *= 0.88f;
                    b.vel.z *= 0.88f;
                    if (col.max.y <= 0.05f)
                    {
                        b.touchedFloor = true;
                    }
                }
                else if (minPen == penBack)
                {
                    b.pos.z -= penBack;
                    b.vel.z = -std::abs(b.vel.z) * restitution;
                }
                else
                {
                    b.pos.z += penFront;
                    b.vel.z = std::abs(b.vel.z) * restitution;
                }

                ballBox = AABB{ b.pos - glm::vec3(BALL_RADIUS), b.pos + glm::vec3(BALL_RADIUS) };
            }

            // Colisión contra UFOs activos
            for (size_t ui = 0; ui < ufos.size(); ++ui)
            {
                TargetUFO& u = ufos[ui];
                if (u.knockedDown) continue;

                AABB ufoBox = GetUfoWorldAABB(u);
                if (AABBIntersect(ballBox, ufoBox))
                {
                    // Impulso hacia atrás (-Z, misma dirección de avance de la pelota hacia el fondo)
                    float impactZ = (b.vel.z < -0.5f) ? glm::clamp(b.vel.z * 0.45f, -3.5f, -1.6f) : -2.2f;
                    u.knockedDown = true;
                    u.vel = glm::vec3(b.vel.x * 0.20f, 1.35f, impactZ);
                    u.rotVel = glm::vec3(-240.0f, 0.0f, 0.0f); // Inclinación hacia atrás sobre eje X

                    // Rebote de la pelota tras impactar al objetivo
                    b.vel.z = std::abs(b.vel.z) * 0.45f + 1.0f;
                    b.vel.x *= 0.55f;
                    b.vel.y = std::max(b.vel.y * 0.4f, 0.8f);

                    objetivosDerribados++;
                    titleNeedsRefresh = true;
                    std::cout << "[Impacto] UFO #" << (ui + 1) << " derribado! ("
                              << objetivosDerribados << "/" << totalObjetivos << ")\n";

                    if (objetivosDerribados >= totalObjetivos && !juegoGanado)
                    {
                        juegoGanado = true;
                        std::cout << "\n========================================\n"
                                  << "  VICTORIA! Todos los UFOs derribados!\n"
                                  << "  Presiona R para reiniciar la partida.\n"
                                  << "========================================\n\n";
                    }
                    break;
                }
            }
        }

        // Regresar la pelota a la bandeja tras caer al piso o pasar varios segundos
        if ((b.touchedFloor && b.groundTimer >= 1.3f) || b.flightTimer >= 5.0f)
        {
            b.state = BallState::ON_TRAY;
            b.pos = b.homePos;
            b.vel = glm::vec3(0.0f);
            b.flightTimer = 0.0f;
            b.groundTimer = 0.0f;
            b.touchedFloor = false;
        }
    }

    // 3. Animación/Física de UFOs (idle o cayendo hacia atrás al ser derribados)
    const float ufoMinSettleX = -cabinetInnerHalfW + 0.12f;
    const float ufoMaxSettleX =  cabinetInnerHalfW - 0.12f;

    for (TargetUFO& u : ufos)
    {
        if (!u.knockedDown)
        {
            u.idlePhase += dt * 1.5f;
            u.rot.y = std::sin(u.idlePhase) * 18.0f;
        }
        else if (!u.settled)
        {
            u.vel.y += gravedad * dt;
            u.pos += u.vel * dt;
            u.rot.x = std::max(-95.0f, u.rot.x + u.rotVel.x * dt);
            u.rot.y += u.rotVel.y * dt;
            u.rot.z += u.rotVel.z * dt;

            // Tope con la pared trasera interna de la máquina (AABB del fondo de la cabina)
            AABB ufoBox = GetUfoWorldAABB(u);
            if (AABBIntersect(ufoBox, cabinetBackWallBox) || ufoBox.min.z < cabinetBackWallBox.max.z)
            {
                u.pos.z += (cabinetBackWallBox.max.z - ufoBox.min.z);
                if (u.vel.z < 0.0f) u.vel.z = 0.0f;
            }
            if (u.pos.x < ufoMinSettleX)
            {
                u.pos.x = ufoMinSettleX;
                u.vel.x = std::abs(u.vel.x) * 0.35f;
            }
            else if (u.pos.x > ufoMaxSettleX)
            {
                u.pos.x = ufoMaxSettleX;
                u.vel.x = -std::abs(u.vel.x) * 0.35f;
            }

            if (u.pos.y <= cabinetFloorWorldY + 0.06f)
            {
                u.pos.y = cabinetFloorWorldY + 0.06f;
                if (std::abs(u.vel.y) > 0.7f)
                {
                    u.vel.y = -u.vel.y * 0.30f;
                    u.vel.x *= 0.6f;
                    u.vel.z = 0.0f;
                }
                else
                {
                    u.vel = glm::vec3(0.0f);
                    u.rotVel = glm::vec3(0.0f);
                    u.settled = true;
                }
            }
        }
    }

    // 4. Retroalimentación visual de victoria en la nave nodriza del techo
    if (juegoGanado && modelRoofShip)
    {
        naveTechoAngle += 140.0f * dt;
        if (naveTechoAngle >= 360.0f) naveTechoAngle -= 360.0f;

        float blink = std::sin(static_cast<float>(glfwGetTime()) * 10.0f);
        if (blink >= 0.0f)
        {
            modelRoofShip->SetTintColor(glm::vec3(1.0f, 0.15f, 0.15f));
        }
        else
        {
            modelRoofShip->SetTintColor(glm::vec3(0.45f, 0.05f, 0.05f));
        }
    }

    if (titleNeedsRefresh)
    {
        UpdateWindowTitle(window);
    }
}

// ============================================================
// Callbacks y procesamiento de entrada
// ============================================================
void FramebufferSizeCallback(GLFWwindow* window, int width, int height)
{
    (void)window;
    windowWidth = width > 0 ? static_cast<unsigned int>(width) : 1;
    windowHeight = height > 0 ? static_cast<unsigned int>(height) : 1;
    glViewport(0, 0, width, height);
}

void MouseCallback(GLFWwindow* window, double xposIn, double yposIn)
{
    (void)window;
    if (isPaused) return;

    float xpos = static_cast<float>(xposIn);
    float ypos = static_cast<float>(yposIn);

    if (firstMouse)
    {
        lastMouseX = xpos;
        lastMouseY = ypos;
        firstMouse = false;
    }

    float xoffset = xpos - lastMouseX;
    float yoffset = lastMouseY - ypos;
    lastMouseX = xpos;
    lastMouseY = ypos;

    camera.ProcessMouseMovement(xoffset, yoffset);
}

void ScrollCallback(GLFWwindow* window, double xoffset, double yoffset)
{
    (void)window;
    (void)xoffset;
    if (isPaused) return;
    camera.ProcessMouseScroll(static_cast<float>(yoffset));
}

void ProcessGameInput(GLFWwindow* window)
{
    // Cerrar ventana con Q o F10
    if (glfwGetKey(window, GLFW_KEY_Q) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_F10) == GLFW_PRESS)
    {
        glfwSetWindowShouldClose(window, true);
    }

    // Alternar PAUSA con ESC (detección de flanco para un toque por pulsación)
    bool escDown = (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS);
    if (escDown && !prevEscDown)
    {
        isPaused = !isPaused;
        if (isPaused)
        {
            glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
            glfwSetWindowTitle(window, "PAUSE");
            std::cout << "PAUSE" << std::endl;
        }
        else
        {
            glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
            firstMouse = true;
            UpdateWindowTitle(window);
        }
    }
    prevEscDown = escDown;

    if (isPaused)
    {
        prevLeftMouseDown = (glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS);
        prevSpaceDown = (glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS);
        prevEDown = (glfwGetKey(window, GLFW_KEY_E) == GLFW_PRESS);
        prevRDown = (glfwGetKey(window, GLFW_KEY_R) == GLFW_PRESS);
        return;
    }

    // Reinicio completo con tecla R
    bool rDown = (glfwGetKey(window, GLFW_KEY_R) == GLFW_PRESS);
    if (rDown && !prevRDown)
    {
        ResetGameState(window);
    }
    prevRDown = rDown;

    // Movimiento horizontal sobre el piso (sin volar)
    glm::vec3 flatFront = glm::vec3(camera.Front.x, 0.0f, camera.Front.z);
    if (glm::length(flatFront) > 1e-4f) flatFront = glm::normalize(flatFront);
    glm::vec3 flatRight = glm::vec3(camera.Right.x, 0.0f, camera.Right.z);
    if (glm::length(flatRight) > 1e-4f) flatRight = glm::normalize(flatRight);

    glm::vec3 moveDir(0.0f);
    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_UP) == GLFW_PRESS)
        moveDir += flatFront;
    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_DOWN) == GLFW_PRESS)
        moveDir -= flatFront;
    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_LEFT) == GLFW_PRESS)
        moveDir -= flatRight;
    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_RIGHT) == GLFW_PRESS)
        moveDir += flatRight;

    if (glm::length(moveDir) > 1e-4f)
    {
        float walkSpeed = 3.0f;
        ResolvePlayerHorizontalMove(glm::normalize(moveDir) * (walkSpeed * deltaTime));
    }

    // Agarre y lanzamiento de pelota
    bool leftMouseDown = (glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS);
    bool spaceDown = (glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS);
    bool eDown = (glfwGetKey(window, GLFW_KEY_E) == GLFW_PRESS);

    bool grabTrigger = ((leftMouseDown && !prevLeftMouseDown) || (eDown && !prevEDown));
    if (heldBallIndex < 0 && grabTrigger)
    {
        int found = FindGrabbableBallIndex();
        if (found >= 0)
        {
            heldBallIndex = found;
            balls[heldBallIndex].state = BallState::HELD;
            balls[heldBallIndex].vel = glm::vec3(0.0f);
            isChargingThrow = false;
            currentThrowForce = MIN_THROW_FORCE;
            if (leftMouseDown) suppressChargeUntilRelease = true;
            UpdateWindowTitle(window);
        }
    }
    else if (heldBallIndex >= 0)
    {
        if (!leftMouseDown) suppressChargeUntilRelease = false;

        bool holdThrowInput = (leftMouseDown && !suppressChargeUntilRelease) || spaceDown;
        bool prevHoldThrowInput = (prevLeftMouseDown && !suppressChargeUntilRelease) || prevSpaceDown;

        if (holdThrowInput)
        {
            if (!isChargingThrow)
            {
                isChargingThrow = true;
                currentThrowForce = MIN_THROW_FORCE;
            }
            else
            {
                currentThrowForce = std::min(MAX_THROW_FORCE, currentThrowForce + CHARGE_RATE * deltaTime);
            }
            UpdateWindowTitle(window);
        }
        else if (isChargingThrow && prevHoldThrowInput && !holdThrowInput)
        {
            // Lanzar pelota estrictamente en dirección camera.Front * fuerza + ligero arco vertical
            Ball& b = balls[heldBallIndex];
            glm::vec3 aimDir = glm::normalize(camera.Front);
            b.pos = camera.Position + aimDir * 0.45f;
            b.vel = aimDir * currentThrowForce;
            b.vel.y += THROW_ARC_Y;
            b.rotAxis = glm::normalize(glm::cross(glm::vec3(0.0f, 1.0f, 0.0f), aimDir) + glm::vec3(0.001f));
            b.state = BallState::THROWN;
            b.flightTimer = 0.0f;
            b.groundTimer = 0.0f;
            b.touchedFloor = false;

            heldBallIndex = -1;
            isChargingThrow = false;
            currentThrowForce = MIN_THROW_FORCE;
            UpdateWindowTitle(window);
        }
    }

    prevLeftMouseDown = leftMouseDown;
    prevSpaceDown = spaceDown;
    prevEDown = eDown;
}

// ============================================================
// Renderizado de escena
// ============================================================
void RenderScene(Shader& shader, const SimpleHud& hud)
{
    glClearColor(0.05f, 0.05f, 0.09f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    shader.use();

    float aspect = (windowHeight > 0) ? static_cast<float>(windowWidth) / static_cast<float>(windowHeight) : 1.0f;
    glm::mat4 projection = glm::perspective(glm::radians(camera.Zoom), aspect, 0.1f, 100.0f);
    glm::mat4 view = camera.GetViewMatrix();
    shader.setMat4("projection", projection);
    shader.setMat4("view", view);
    shader.setVec3("viewPos", camera.Position);
    shader.setFloat("shininess", 32.0f);

    // Iluminación direccional principal de la sala arcade
    shader.setVec3("dirLight.direction", glm::vec3(-0.25f, -1.0f, -0.35f));
    shader.setVec3("dirLight.ambient",   glm::vec3(0.55f, 0.55f, 0.60f));
    shader.setVec3("dirLight.diffuse",   glm::vec3(0.75f, 0.75f, 0.72f));
    shader.setVec3("dirLight.specular",  glm::vec3(0.35f, 0.35f, 0.35f));

    // 1. Sala cerrada (piso, 4 paredes y techo)
    if (roomMesh)
    {
        shader.setVec3("tintColor", glm::vec3(1.0f));
        shader.setMat4("model", glm::mat4(1.0f));
        roomMesh->Draw(shader);
    }

    // 2. Máquina principal
    if (modelMainMachine)
    {
        modelMainMachine->SetTintColor(glm::vec3(1.0f));
        shader.setMat4("model", mainMachineTransform);
        modelMainMachine->Draw(shader);
    }

    // 3. Nave nodriza del techo (centrada y escalada proporcionalmente al techo)
    if (modelRoofShip)
    {
        glm::mat4 roofMat(1.0f);
        roofMat = glm::translate(roofMat, roofShipWorldBasePos);
        roofMat = glm::rotate(roofMat, glm::radians(180.0f + naveTechoAngle), glm::vec3(0.0f, 1.0f, 0.0f));
        roofMat = glm::scale(roofMat, glm::vec3(roofShipScale));
        roofMat = glm::translate(roofMat, glm::vec3(-roofShipLocalCenter.x, 0.0f, -roofShipLocalCenter.z));
        shader.setMat4("model", roofMat);
        modelRoofShip->Draw(shader);
    }

    // 4. Máquinas arcade decorativas laterales (azul, rojo y morado)
    if (modelGenericMachine)
    {
        for (const DecorativeMachine& mac : decorativeMachines)
        {
            modelGenericMachine->SetTintColor(mac.tint);
            shader.setMat4("model", mac.transform);
            modelGenericMachine->Draw(shader);
        }
        modelGenericMachine->SetTintColor(glm::vec3(1.0f));
    }

    // 5. UFOs objetivo en las 3 repisas
    if (modelTargetUfo)
    {
        modelTargetUfo->SetTintColor(glm::vec3(1.0f));
        for (const TargetUFO& u : ufos)
        {
            glm::mat4 m = glm::translate(glm::mat4(1.0f), u.pos);
            m = glm::rotate(m, glm::radians(u.rot.x), glm::vec3(1.0f, 0.0f, 0.0f));
            m = glm::rotate(m, glm::radians(u.rot.y), glm::vec3(0.0f, 1.0f, 0.0f));
            m = glm::rotate(m, glm::radians(u.rot.z), glm::vec3(0.0f, 0.0f, 1.0f));
            m = glm::scale(m, glm::vec3(ufoScale));
            shader.setMat4("model", m);
            modelTargetUfo->Draw(shader);
        }
    }

    // 6. Pelotas
    for (const Ball& b : balls)
    {
        glm::mat4 m = glm::translate(glm::mat4(1.0f), b.pos);
        m = glm::rotate(m, glm::radians(b.rotAngle), b.rotAxis);
        m = glm::scale(m, glm::vec3(ballScale));
        shader.setMat4("model", m);

        if (modelBall)
        {
            modelBall->SetTintColor(glm::vec3(1.0f));
            modelBall->Draw(shader);
        }
        else if (fallbackBallMesh)
        {
            shader.setVec3("tintColor", glm::vec3(1.0f));
            fallbackBallMesh->Draw(shader);
        }
    }

    // 7. HUD 2D (mira y barra de fuerza)
    bool canGrab = (FindGrabbableBallIndex() >= 0);
    float forceRatio = (currentThrowForce - MIN_THROW_FORCE) / (MAX_THROW_FORCE - MIN_THROW_FORCE);
    hud.Render(windowWidth, windowHeight, canGrab, (heldBallIndex >= 0), isChargingThrow, forceRatio);
}

// ============================================================
// Función Principal
// ============================================================
int main()
{
    if (!glfwInit())
    {
        std::cerr << "Error al inicializar GLFW\n";
        return -1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif

    GLFWwindow* window = glfwCreateWindow(static_cast<int>(windowWidth),
                                          static_cast<int>(windowHeight),
                                          "Alien Blast 3D - Hit the UFO",
                                          nullptr, nullptr);
    if (!window)
    {
        std::cerr << "Falla al crear ventana GLFW\n";
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
    {
        std::cerr << "Falla al inicializar GLAD\n";
        glfwTerminate();
        return -1;
    }

    glfwSetFramebufferSizeCallback(window, FramebufferSizeCallback);
    glfwSetCursorPosCallback(window, MouseCallback);
    glfwSetScrollCallback(window, ScrollCallback);
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

    glEnable(GL_DEPTH_TEST);

    Shader sceneShader("vertexShaderC.vs", "fragmentShaderC.fs");
    SimpleHud hud;
    hud.Init();

    if (!LoadAllModelsFromDirectory("Modelos"))
    {
        std::cerr << "ERROR: Faltan modelos obligatorios en Modelos/\n";
        hud.Cleanup();
        glfwTerminate();
        return -1;
    }

    BuildSceneAndColliders();
    ResetGameState(window);

    std::cout << "\nControles:\n"
              << "  WASD / Flechas : Caminar por la sala (altura ojos: " << playerEyeHeight << ")\n"
              << "  Raton          : Mirar alrededor\n"
              << "  E o Clic Izq   : Agarrar pelota de la bandeja\n"
              << "  Clic Izq / Esp : Mantener para cargar fuerza (" << MIN_THROW_FORCE << "-" << MAX_THROW_FORCE << ") y soltar para lanzar\n"
              << "  R              : Reiniciar partida\n"
              << "  ESC            : Pausar / Reanudar (PAUSE)\n"
              << "  Q / F10        : Salir\n\n";

    while (!glfwWindowShouldClose(window))
    {
        float currentTime = static_cast<float>(glfwGetTime());
        deltaTime = std::min(0.05f, currentTime - lastFrameTime);
        lastFrameTime = currentTime;

        ProcessGameInput(window);
        if (!isPaused)
        {
            UpdatePhysics(deltaTime, window);
        }
        RenderScene(sceneShader, hud);

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    hud.Cleanup();
    glfwTerminate();
    return 0;
}

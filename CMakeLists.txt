cmake_minimum_required(VERSION 3.16)
project(AlienBlast_3D LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(main
    main.cpp
    stb_image.cpp
    Librerias/glad.c
)

target_include_directories(main PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/Librerias
)

if(MSVC)
    target_compile_options(main PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/W4>)
else()
    target_compile_options(main PRIVATE $<$<COMPILE_LANGUAGE:CXX>:-Wall -Wextra>)
endif()

if(WIN32)
    target_compile_definitions(main PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
endif()

# OpenGL
find_package(OpenGL REQUIRED)
target_link_libraries(main PRIVATE OpenGL::GL)

# GLM (opcional si ya está instalado en el sistema o vcpkg/MSYS2)
find_package(glm CONFIG QUIET)
if(TARGET glm::glm)
    target_link_libraries(main PRIVATE glm::glm)
else()
    find_path(GLM_INCLUDE_DIR glm/glm.hpp)
    if(GLM_INCLUDE_DIR)
        target_include_directories(main PRIVATE ${GLM_INCLUDE_DIR})
    endif()
endif()

# GLFW
find_package(glfw3 CONFIG QUIET)
if(TARGET glfw)
    target_link_libraries(main PRIVATE glfw)
elseif(TARGET glfw3)
    target_link_libraries(main PRIVATE glfw3)
else()
    find_library(GLFW_LIBRARY NAMES glfw3 glfw REQUIRED)
    target_link_libraries(main PRIVATE ${GLFW_LIBRARY})
endif()

# Assimp
find_package(assimp CONFIG QUIET)
if(TARGET assimp::assimp)
    target_link_libraries(main PRIVATE assimp::assimp)
else()
    find_library(ASSIMP_LIBRARY NAMES assimp REQUIRED)
    target_link_libraries(main PRIVATE ${ASSIMP_LIBRARY})
endif()

# Bibliotecas de plataforma
if(WIN32)
    target_link_libraries(main PRIVATE gdi32)
else()
    target_link_libraries(main PRIVATE ${CMAKE_DL_LIBS})
endif()

# Copiar shaders y recursos al directorio del ejecutable tras compilar
add_custom_command(TARGET main POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${CMAKE_CURRENT_SOURCE_DIR}/vertexShaderC.vs
        $<TARGET_FILE_DIR:main>/vertexShaderC.vs
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${CMAKE_CURRENT_SOURCE_DIR}/fragmentShaderC.fs
        $<TARGET_FILE_DIR:main>/fragmentShaderC.fs
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_CURRENT_SOURCE_DIR}/Modelos
        $<TARGET_FILE_DIR:main>/Modelos
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_CURRENT_SOURCE_DIR}/Imagenes
        $<TARGET_FILE_DIR:main>/Imagenes
)

set_property(TARGET main PROPERTY VS_DEBUGGER_WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})

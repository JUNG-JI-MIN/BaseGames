/*
Copyright 2022 Lee Taek Hee (Tech University of Korea)

This program is free software: you can redistribute it and/or modify
it under the terms of the What The Hell License. Do it plz.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY.
*/

#include "stdafx.h"
#include <algorithm>
#include <chrono>
#include <cctype>
#include <cstdint>
#include <iostream>
#include <sstream>
#include <windows.h>
#include "Dependencies/glew.h"
#include "Dependencies/freeglut.h"
#include "Renderer.h"
#include "World.h"

namespace
{
Renderer* renderer = nullptr;
World world;
bool keys[256] = {};
bool arrows[256] = {};
using Clock = std::chrono::steady_clock;
Clock::time_point lastTick;
float worldTime = 0;

void UpdateFrameStatistics()
{
    const auto now = Clock::now();
    static Clock::time_point sampleStart;
    static unsigned int frameCount = 0;
    static bool sampleStarted = false;
    static std::uint64_t totalDrawCalls = 0;
    static std::uint64_t minimumDrawCalls = 0;
    static std::uint64_t maximumDrawCalls = 0;

    if (!sampleStarted)
    {
        sampleStart = now;
        sampleStarted = true;
        return;
    }

    ++frameCount;
    const std::uint64_t drawCalls = renderer->FrameDrawCalls();
    totalDrawCalls += drawCalls;
    minimumDrawCalls = frameCount == 1 ? drawCalls : (std::min)(minimumDrawCalls, drawCalls);
    maximumDrawCalls = frameCount == 1 ? drawCalls : (std::max)(maximumDrawCalls, drawCalls);

    const double elapsed = std::chrono::duration<double>(now - sampleStart).count();
    if (elapsed < .5)
    {
        return;
    }

    // Measure completed frame intervals, including updates, timer waits and buffer swaps.
    const double fps = frameCount / elapsed;
    const double frameMilliseconds = elapsed * 1000.0 / frameCount;
    std::ostringstream title;
    title.precision(1);
    title << std::fixed << "BaseGames (" << fps << " FPS / " << frameMilliseconds << " ms)"
          << " | E: interact | 1-3: choose | J: journal | WASD: move | Wheel: zoom"
          << " | " << world.PlayerX() << ", " << world.PlayerY() << " | chunks " << world.LoadedChunks()
          << " | zoom " << world.Zoom() << " | HDR " << (renderer->PostProcessingActive() ? "ON" : "OFF")
          << " | exposure " << renderer->Exposure();
    glutSetWindowTitle(title.str().c_str());

    // Log a summary instead of writing every frame, which would distort the measurement.
    std::ostringstream log;
    log.precision(1);
    log << std::fixed << "[Performance] FPS=" << fps << " | Frame=" << frameMilliseconds
        << " ms | DrawCalls/frame: last=" << drawCalls
        << " avg=" << static_cast<double>(totalDrawCalls) / frameCount << " min=" << minimumDrawCalls
        << " max=" << maximumDrawCalls << " | samples=" << frameCount << '\n';
    std::cout << log.str() << std::flush;

    sampleStart = now;
    frameCount = 0;
    totalDrawCalls = 0;
}

void Close()
{
    // freeglut invokes this while the window's GL context is still available.
    delete renderer;
    renderer = nullptr;
}

void Display()
{
    if (!renderer)
    {
        return;
    }
    renderer->BeginFrame();
    world.Draw(*renderer, worldTime);
    renderer->EndFrame();
    glutSwapBuffers();
    UpdateFrameStatistics();
}

void Resize(int width, int height)
{
    if (!renderer)
    {
        return;
    }
    renderer->Resize(width, height);
    world.Update(0, 0, 0, renderer->Width(), renderer->Height());
    glutPostRedisplay();
}

void Tick(int)
{
    if (!renderer)
    {
        return;
    }
    const auto now = Clock::now();
    const float dt = (std::min)(.05f, std::chrono::duration<float>(now - lastTick).count());
    lastTick = now;
    // Clear held input when focus moves away, even if key-up was not delivered.
    const bool focused = GetActiveWindow() && GetForegroundWindow() == GetActiveWindow();
    if (!focused)
    {
        std::fill(keys, keys + 256, false);
        std::fill(arrows, arrows + 256, false);
    }
    const float x =
        static_cast<float>((keys['d'] || arrows[GLUT_KEY_RIGHT]) - (keys['a'] || arrows[GLUT_KEY_LEFT]));
    const float y =
        static_cast<float>((keys['s'] || arrows[GLUT_KEY_DOWN]) - (keys['w'] || arrows[GLUT_KEY_UP]));
    world.Update(focused ? dt : 0.f, x, y, renderer->Width(), renderer->Height());
    worldTime += dt;
    glutPostRedisplay();
    glutTimerFunc(16, Tick, 0);
}

void KeyDown(unsigned char key, int, int)
{
    if (key == 27)
    {
        if (world.ClosePanel())
        {
            return;
        }
        Close();
        glutLeaveMainLoop();
        return;
    }
    key = static_cast<unsigned char>(std::tolower(key));
    if (!keys[key])
    {
        if (key == 'g')
        {
            world.ToggleGrid();
        }
        if (key == 'h')
        {
            renderer->TogglePostProcessing();
        }
        if (key == '[')
        {
            renderer->AdjustExposure(-.1f);
        }
        if (key == ']')
        {
            renderer->AdjustExposure(.1f);
        }
        if (key == 'e')
        {
            world.Interact();
        }
        if (key == 'j')
        {
            world.ToggleJournal();
        }
        if (key >= '1' && key <= '3')
        {
            world.Choose(key - '0');
        }
        if (key == 'r')
        {
            world.ResetView();
        }
        if (key == '+' || key == '=')
        {
            world.ChangeZoom(1.1f);
        }
        if (key == '-' || key == '_')
        {
            world.ChangeZoom(1.f / 1.1f);
        }
    }
    keys[key] = true;
}

void KeyUp(unsigned char key, int, int)
{
    keys[static_cast<unsigned char>(std::tolower(key))] = false;
}

void SpecialDown(int key, int, int)
{
    if (key >= 0 && key < 256)
    {
        arrows[key] = true;
    }
}

void SpecialUp(int key, int, int)
{
    if (key >= 0 && key < 256)
    {
        arrows[key] = false;
    }
}

void Wheel(int, int direction, int, int)
{
    world.ChangeZoom(direction > 0 ? 1.1f : 1.f / 1.1f);
}
}

int main(int argc, char** argv)
{
    glutInit(&argc, argv);
    glutInitContextVersion(3, 3);
    glutInitContextProfile(GLUT_CORE_PROFILE);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA);
    glutInitWindowSize(1280, 800);
    const int window = glutCreateWindow("BaseGames | Rendering prototype");
    if (window <= 0)
    {
        return 1;
    }
    glutSetOption(GLUT_ACTION_ON_WINDOW_CLOSE, GLUT_ACTION_GLUTMAINLOOP_RETURNS);
    glewExperimental = GL_TRUE;
    const GLenum result = glewInit();
    if (result != GLEW_OK || !GLEW_VERSION_3_3)
    {
        std::cerr << "OpenGL 3.3 is required. GLEW: " << glewGetErrorString(result) << '\n';
        glutDestroyWindow(window);
        return 1;
    }
    renderer = new Renderer(1280, 800);
    if (!renderer->IsInitialized())
    {
        std::cerr << "Renderer initialization failed. See the shader error above.\n";
        Close();
        glutDestroyWindow(window);
        return 1;
    }
    world.Update(0, 0, 0, renderer->Width(), renderer->Height());
    std::cout << "BaseGames - Level 1: Ashen Frontier\n"
              << "WASD / arrows: move; auto-aim/fire/pickup; wheel: zoom; E: interact; J: journal.\n"
              << "R: retry after defeat or victory, otherwise reset zoom; H: postprocess; Esc: close/exit.\n"
              << "Random seed per launch; retry keeps the seed. Save/load and death inheritance are not "
                 "implemented.\n"
              << "Performance: FPS, frame interval and draw calls/frame logged every 0.5 seconds.\n";
    glutDisplayFunc(Display);
    glutReshapeFunc(Resize);
    glutKeyboardFunc(KeyDown);
    glutKeyboardUpFunc(KeyUp);
    glutSpecialFunc(SpecialDown);
    glutSpecialUpFunc(SpecialUp);
    glutMouseWheelFunc(Wheel);
    glutCloseFunc(Close);
    glutIgnoreKeyRepeat(1);
    lastTick = Clock::now();
    glutTimerFunc(16, Tick, 0);
    glutMainLoop();
    return 0;
}

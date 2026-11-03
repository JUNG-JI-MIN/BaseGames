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
#include <stdexcept>
#include <windows.h>
#include "Dependencies/glew.h"
#include "Dependencies/freeglut.h"
#include "Renderer.h"
#include "World.h"
#include "MonitorClient.h"

namespace
{
Renderer* renderer = nullptr;
World world;
MonitorClient monitor;
std::string monitorWorldId;
bool keys[256] = {};
bool arrows[256] = {};
using Clock = std::chrono::steady_clock;
Clock::time_point lastTick;
Clock::time_point nextMonitorSnapshot;
std::uint64_t monitorSequence = 0;
float worldTime = 0;
double pendingUpdateMs = 0;

void UpdateFrameStatistics(double cpuMs, double swapMs)
{
    const auto now = Clock::now();
    static Clock::time_point sampleStart;
    static unsigned int frameCount = 0;
    static bool sampleStarted = false;
    static std::uint64_t totalDrawCalls = 0;
    static std::uint64_t minimumDrawCalls = 0;
    static std::uint64_t maximumDrawCalls = 0;
    static std::uint64_t builds = 0, loads = 0, misses = 0, hits = 0, uploadBytes = 0;
    static double totalCpuMs = 0, totalSwapMs = 0;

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
    const auto& stats = renderer->FrameStats();
    builds += stats.meshBuilds;
    loads += stats.diskLoads;
    misses += stats.cacheMisses;
    hits += stats.cacheHits;
    uploadBytes += stats.atlasUploadBytes + stats.instanceUploadBytes;
    totalCpuMs += cpuMs;
    totalSwapMs += swapMs;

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
          << " | E: interact | 1-5: choose | N: society | K/F: PK | V: work | WASD: move"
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
        << " max=" << maximumDrawCalls << " | samples=" << frameCount
        << " | Draws(last W/UI/Post)=" << stats.worldDraws << '/' << stats.uiDraws << '/' << stats.postDraws
        << " | CPU render(avg)=" << totalCpuMs / frameCount << " ms | Swap(avg)=" << totalSwapMs / frameCount
        << " ms | Cache(window hit/miss/build/load)=" << hits << '/' << misses << '/' << builds << '/'
        << loads << " | Upload(avg KiB)=" << uploadBytes / (1024.0 * frameCount) << '\n';
    std::cout << log.str() << std::flush;
    PerformanceLog::Get().Event("summary", log.str().substr(0, log.str().size() - 1));
    PerformanceLog::Get().Event(
        "scene",
        "frame=" + std::to_string(stats.frame) + " player_x=" + std::to_string(world.PlayerX()) +
            " player_y=" + std::to_string(world.PlayerY()) +
            " chunks=" + std::to_string(world.LoadedChunks()) + " zoom=" + std::to_string(world.Zoom()) +
            " hdr=" + std::to_string(renderer->PostProcessingActive()));
    PerformanceLog::Get().Flush();

    sampleStart = now;
    frameCount = 0;
    totalDrawCalls = 0;
    builds = loads = misses = hits = uploadBytes = 0;
    totalCpuMs = totalSwapMs = 0;
}

void Close()
{
    monitor.Stop();
    // freeglut invokes this while the window's GL context is still available.
    delete renderer;
    renderer = nullptr;
    PerformanceLog::Get().Flush();
}

void Display()
{
    if (!renderer)
    {
        return;
    }
    const auto start = Clock::now();
    renderer->BeginFrame();
    world.Draw(*renderer, worldTime);
    renderer->EndFrame();
    const auto beforeSwap = Clock::now();
    glutSwapBuffers();
    const auto presented = Clock::now();
    static Clock::time_point previousPresent;
    static bool hasPrevious = false;
    const double intervalMs =
        hasPrevious ? std::chrono::duration<double, std::milli>(presented - previousPresent).count() : -1;
    const double cpuMs = std::chrono::duration<double, std::milli>(beforeSwap - start).count();
    const double swapMs = std::chrono::duration<double, std::milli>(presented - beforeSwap).count();
    PerformanceLog::Get().Frame(renderer->FrameStats(),
                                intervalMs,
                                cpuMs,
                                pendingUpdateMs,
                                swapMs,
                                renderer->Width(),
                                renderer->Height(),
                                renderer->PostProcessingActive());
    previousPresent = presented;
    hasPrevious = true;
    pendingUpdateMs = 0;
    UpdateFrameStatistics(cpuMs, swapMs);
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
    const auto updateStart = Clock::now();
    world.Update(dt, x, y, renderer->Width(), renderer->Height());
    if (monitor.Enabled() && now >= nextMonitorSnapshot)
    {
        monitor.Publish(world.MonitorSnapshot(monitorWorldId, monitor.SessionId(), ++monitorSequence));
        nextMonitorSnapshot = now + std::chrono::seconds(1);
    }
    pendingUpdateMs += std::chrono::duration<double, std::milli>(Clock::now() - updateStart).count();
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
        if (key == 'k')
        {
            world.TogglePK();
        }
        if (key == 't')
        {
            world.ToggleHunting();
        }
        if (key == 'f')
        {
            world.AttackNpc();
        }
        if (key == '\t')
        {
            world.CycleNpc();
        }
        if (key == 'n')
        {
            world.ToggleSociety();
        }
        if (key == 'v')
        {
            world.WorkNearby();
        }
        if (key == 'b')
        {
            world.SendLetter();
        }
        if (key >= '1' && key <= '5')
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
    unsigned short monitorPort = 8765;
    bool monitorEnabled = true;
    // Strip our option before freeglut sees it. Seed replay makes cache and performance comparisons
    // repeatable.
    int remaining = 1;
    for (int i = 1; i < argc; ++i)
    {
        const std::string option = argv[i];
        if (option == "--no-monitor")
        {
            monitorEnabled = false;
            continue;
        }
        if (option == "--world-id" || option == "--monitor-port")
        {
            if (++i >= argc)
            {
                std::cerr << option << " requires a value.\n";
                return 1;
            }
            const std::string value = argv[i];
            if (option == "--world-id")
            {
                if (value.empty() || value.size() > 64 ||
                    value.find_first_not_of(
                        "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.-") !=
                        std::string::npos)
                {
                    std::cerr << "--world-id: use 1-64 letters, digits, dots, dashes or underscores.\n";
                    return 1;
                }
                monitorWorldId = value;
            }
            else
            {
                try
                {
                    if (value.empty() || value.find_first_not_of("0123456789") != std::string::npos)
                    {
                        throw std::invalid_argument("port");
                    }
                    const unsigned long parsed = std::stoul(value);
                    if (parsed < 1 || parsed > 65535)
                    {
                        throw std::invalid_argument("port");
                    }
                    monitorPort = static_cast<unsigned short>(parsed);
                }
                catch (const std::exception&)
                {
                    std::cerr << "--monitor-port must be 1-65535.\n";
                    return 1;
                }
            }
            continue;
        }
        if (std::string(argv[i]) == "--seed")
        {
            if (++i >= argc)
            {
                std::cerr << "--seed requires an unsigned decimal integer.\n";
                return 1;
            }
            try
            {
                const std::string value = argv[i];
                if (value.empty() || value.find_first_not_of("0123456789") != std::string::npos)
                {
                    throw std::invalid_argument("seed");
                }
                world.SetSeed(std::stoull(value));
            }
            catch (const std::exception&)
            {
                std::cerr << "Invalid --seed value.\n";
                return 1;
            }
        }
        else
        {
            argv[remaining++] = argv[i];
        }
    }
    argc = remaining;
    argv[argc] = nullptr;
    glutInit(&argc, argv);
    glutInitContextVersion(3, 3);
    glutInitContextProfile(GLUT_CORE_PROFILE);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA);
    glutInitWindowSize(1280, 800);
    const int window = glutCreateWindow("BaseGames | Living World Prototype");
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
        std::cerr << "Renderer initialization failed. See the initialization errors above.\n";
        Close();
        glutDestroyWindow(window);
        return 1;
    }
    world.Update(0, 0, 0, renderer->Width(), renderer->Height());
    if (monitorEnabled)
    {
        if (monitorWorldId.empty())
        {
            monitorWorldId = "world-" + std::to_string(world.Seed());
        }
        monitor.Start(monitorWorldId, monitorPort);
    }
    PerformanceLog::Get().Event("world",
                                "seed=" + std::to_string(world.Seed()) +
                                    " timer_ms=16 viewport=" + std::to_string(renderer->Width()) + "x" +
                                    std::to_string(renderer->Height()));
    std::cout
        << "BaseGames - Living World Prototype\n"
        << "WASD / arrows: move; auto-aim/fire/pickup; wheel: zoom; E: interact; J: journal.\n"
        << "Tab: select NPC; 1-5: dialogue/trade; N: society inspector; K: toggle PK; F: attack NPC.\n"
        << "V: work at field/hunting ground/ruins, otherwise eat food. R: new life after death / reset "
           "zoom.\n"
        << "Death creates an independent NPC with your name and history. The world continues across lives.\n"
        << "H: postprocess; Esc: close panel/exit. NPC simulation continues during panels and loss of "
           "focus.\n"
        << "Session only: quitting loses society state. --seed replays terrain, not saved characters.\n"
        << "NPC decisions, paths, economy and inheritance are logged as society/* events in Diagnostics.\n"
        << "Performance: console summary every 0.5 seconds; per-frame CSV and mesh events in Diagnostics.\n"
        << "World seed: " << world.Seed() << " (replay with --seed " << world.Seed() << ").\n";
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
    monitor.Stop();
    return 0;
}

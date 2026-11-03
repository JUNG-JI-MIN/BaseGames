/*
Copyright 2022 Lee Taek Hee (Tech University of Korea)

This program is free software: you can redistribute it and/or modify
it under the terms of the What The Hell License. Do it plz.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY.
*/

#include "stdafx.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

#include "Dependencies/GLEW/include/GL/glew.h"
#include "Dependencies/GLFW/include/GLFW/glfw3.h"
#include "Renderer.h"
#include "World.h"
#include "MonitorClient.h"

namespace
{
Renderer* renderer = nullptr;
GLFWwindow* gameWindow = nullptr;
World world;
MonitorClient monitor;
std::string monitorWorldId;
std::array<bool, GLFW_KEY_LAST + 1> keys = {};
using Clock = std::chrono::steady_clock;
Clock::time_point lastTick;
Clock::time_point nextMonitorSnapshot;
std::uint64_t monitorSequence = 0;
float worldTime = 0;
double pendingUpdateMs = 0;

struct LaunchOptions
{
    unsigned short monitorPort = 8765;
    bool monitorEnabled = true;
    bool verticalSync = false;
    double framesPerSecondLimit = 60;
    double benchmarkSeconds = 0;
};

void PrintUsage()
{
    std::cout << "BaseGames - Living World Prototype\n"
              << "Usage: SimpleGame.exe [options]\n"
              << "  --no-monitor             Disable the local JSON monitor endpoint.\n"
              << "  --world-id ID            Choose the monitor world ID.\n"
              << "  --monitor-port PORT      Set the local monitor port (1-65535).\n"
              << "  --seed NUMBER            Replay terrain and village placement.\n"
              << "  --fps-limit NUMBER       Cap FPS (0 disables the cap; default 60).\n"
              << "  --vsync                  Wait for the display refresh instead of uncapped swap.\n"
              << "  --benchmark-seconds SEC  Exit automatically after a timed performance capture.\n"
              << "  --help                   Show this help.\n"
              << "WASD/arrows: move; wheel: zoom; E: interact; J: journal; Tab: select NPC.\n"
              << "1-5: choose; N: society; K: toggle PK; F: attack NPC; V: work/eat; B: letter.\n"
              << "T: hunting; G: grid; H: postprocess; R: reset view; Esc: close panel/exit.\n";
}

bool ParseArguments(int argc, char** argv, LaunchOptions& options, bool& helpRequested)
{
    for (int i = 1; i < argc; ++i)
    {
        const std::string option = argv[i];
        if (option == "--help" || option == "-h")
        {
            helpRequested = true;
            continue;
        }
        if (option == "--no-monitor")
        {
            options.monitorEnabled = false;
            continue;
        }
        if (option == "--vsync")
        {
            options.verticalSync = true;
            continue;
        }
        if (option == "--world-id" || option == "--monitor-port" || option == "--seed" ||
            option == "--fps-limit" || option == "--benchmark-seconds")
        {
            if (++i >= argc)
            {
                std::cerr << option << " requires a value.\n";
                return false;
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
                    return false;
                }
                monitorWorldId = value;
                continue;
            }

            if (option == "--monitor-port")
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
                    options.monitorPort = static_cast<unsigned short>(parsed);
                }
                catch (const std::exception&)
                {
                    std::cerr << "--monitor-port must be 1-65535.\n";
                    return false;
                }
                continue;
            }

            if (option == "--seed")
            {
                try
                {
                    if (value.empty() || value.find_first_not_of("0123456789") != std::string::npos)
                    {
                        throw std::invalid_argument("seed");
                    }
                    world.SetSeed(std::stoull(value));
                }
                catch (const std::exception&)
                {
                    std::cerr << "Invalid --seed value.\n";
                    return false;
                }
                continue;
            }

            try
            {
                std::size_t parsedCharacters = 0;
                const double parsed = std::stod(value, &parsedCharacters);
                if (parsedCharacters != value.size() || !std::isfinite(parsed))
                {
                    throw std::invalid_argument("number");
                }

                if (option == "--fps-limit")
                {
                    if (parsed < 0 || parsed > 1000)
                    {
                        throw std::invalid_argument("fps");
                    }
                    options.framesPerSecondLimit = parsed;
                }
                else
                {
                    if (parsed < 1 || parsed > 3600)
                    {
                        throw std::invalid_argument("duration");
                    }
                    options.benchmarkSeconds = parsed;
                }
            }
            catch (const std::exception&)
            {
                std::cerr << "Invalid value for " << option << ".\n";
                return false;
            }
            continue;
        }

        std::cerr << "Unknown option: " << option << '\n';
        return false;
    }

    return true;
}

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

    const double fps = frameCount / elapsed;
    const double frameMilliseconds = elapsed * 1000.0 / frameCount;
    std::ostringstream title;
    title.precision(1);
    title << std::fixed << "BaseGames (" << fps << " FPS / " << frameMilliseconds << " ms)"
          << " | E: interact | 1-5: choose | N: society | K/F: PK | V: work | WASD: move"
          << " | " << world.PlayerX() << ", " << world.PlayerY() << " | chunks " << world.LoadedChunks()
          << " | zoom " << world.Zoom() << " | HDR " << (renderer->PostProcessingActive() ? "ON" : "OFF")
          << " | exposure " << renderer->Exposure();
    glfwSetWindowTitle(gameWindow, title.str().c_str());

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

void OnGlfwError(int error, const char* description)
{
    const std::string message = description ? description : "(no description)";
    std::cerr << "[GLFW] " << error << ": " << message << '\n';
    PerformanceLog::Get().Event("glfw_error", std::to_string(error) + " " + message);
}

void ClearHeldKeys()
{
    keys.fill(false);
}

void OnFocusChanged(GLFWwindow*, int focused)
{
    if (focused == GLFW_FALSE)
    {
        ClearHeldKeys();
    }
}

void OnFramebufferResized(GLFWwindow*, int width, int height)
{
    if (!renderer || width <= 0 || height <= 0)
    {
        return;
    }

    renderer->Resize(width, height);
    PerformanceLog::Get().Event("window_resize",
                                "framebuffer=" + std::to_string(width) + "x" + std::to_string(height));
}

void ChangeZoom(double amount)
{
    const double boundedAmount = (std::max)(-10.0, (std::min)(10.0, amount));
    world.ChangeZoom(std::pow(1.1f, static_cast<float>(boundedAmount)));
}

void HandleKeyPress(int key, int modifiers)
{
    if (key == GLFW_KEY_G)
    {
        world.ToggleGrid();
    }
    else if (key == GLFW_KEY_H)
    {
        renderer->TogglePostProcessing();
    }
    else if (key == GLFW_KEY_LEFT_BRACKET)
    {
        renderer->AdjustExposure(-.1f);
    }
    else if (key == GLFW_KEY_RIGHT_BRACKET)
    {
        renderer->AdjustExposure(.1f);
    }
    else if (key == GLFW_KEY_E)
    {
        world.Interact();
    }
    else if (key == GLFW_KEY_J)
    {
        world.ToggleJournal();
    }
    else if (key == GLFW_KEY_K)
    {
        world.TogglePK();
    }
    else if (key == GLFW_KEY_T)
    {
        world.ToggleHunting();
    }
    else if (key == GLFW_KEY_F)
    {
        world.AttackNpc();
    }
    else if (key == GLFW_KEY_TAB)
    {
        world.CycleNpc();
    }
    else if (key == GLFW_KEY_N)
    {
        world.ToggleSociety();
    }
    else if (key == GLFW_KEY_V)
    {
        world.WorkNearby();
    }
    else if (key == GLFW_KEY_B)
    {
        world.SendLetter();
    }
    else if (key >= GLFW_KEY_1 && key <= GLFW_KEY_5)
    {
        world.Choose(key - GLFW_KEY_0);
    }
    else if (key == GLFW_KEY_R)
    {
        world.ResetView();
    }
    else if (key == GLFW_KEY_EQUAL || key == GLFW_KEY_KP_ADD ||
             (key == GLFW_KEY_KP_EQUAL && (modifiers & GLFW_MOD_SHIFT) != 0))
    {
        world.ChangeZoom(1.1f);
    }
    else if (key == GLFW_KEY_MINUS || key == GLFW_KEY_KP_SUBTRACT)
    {
        world.ChangeZoom(1.f / 1.1f);
    }
}

void OnKey(GLFWwindow* window, int key, int, int action, int modifiers)
{
    if (key < 0 || key > GLFW_KEY_LAST)
    {
        return;
    }

    if (action == GLFW_RELEASE)
    {
        keys[static_cast<std::size_t>(key)] = false;
        return;
    }

    if (action != GLFW_PRESS)
    {
        return;
    }

    if (key == GLFW_KEY_ESCAPE)
    {
        if (!world.ClosePanel())
        {
            glfwSetWindowShouldClose(window, GLFW_TRUE);
        }
        return;
    }

    if (!keys[static_cast<std::size_t>(key)])
    {
        HandleKeyPress(key, modifiers);
    }
    keys[static_cast<std::size_t>(key)] = true;
}

void OnScroll(GLFWwindow*, double, double yOffset)
{
    ChangeZoom(yOffset);
}

void UpdateWorld(float dt, Clock::time_point now)
{
    const float x = static_cast<float>((keys[GLFW_KEY_D] || keys[GLFW_KEY_RIGHT]) -
                                       (keys[GLFW_KEY_A] || keys[GLFW_KEY_LEFT]));
    const float y = static_cast<float>((keys[GLFW_KEY_S] || keys[GLFW_KEY_DOWN]) -
                                       (keys[GLFW_KEY_W] || keys[GLFW_KEY_UP]));
    const auto updateStart = Clock::now();
    world.Update(dt, x, y, renderer->Width(), renderer->Height());
    if (monitor.Enabled() && now >= nextMonitorSnapshot)
    {
        monitor.Publish(world.MonitorSnapshot(monitorWorldId, monitor.SessionId(), ++monitorSequence));
        nextMonitorSnapshot = now + std::chrono::seconds(1);
    }
    pendingUpdateMs += std::chrono::duration<double, std::milli>(Clock::now() - updateStart).count();
    worldTime += dt;
}

double WaitUntil(Clock::time_point deadline)
{
    double totalWaitMs = 0;
    while (!glfwWindowShouldClose(gameWindow))
    {
        const auto now = Clock::now();
        if (now >= deadline)
        {
            break;
        }

        const double remaining = std::chrono::duration<double>(deadline - now).count();
        const auto waitStart = Clock::now();
        glfwWaitEventsTimeout(remaining);
        totalWaitMs += std::chrono::duration<double, std::milli>(Clock::now() - waitStart).count();
    }
    return totalWaitMs;
}

void RenderFrame(Clock::time_point deadline, Clock::time_point& previousPresent, bool& hasPreviousPresent)
{
    const auto start = Clock::now();
    renderer->BeginFrame();
    world.Draw(*renderer, worldTime);
    renderer->EndFrame();
    const auto beforeSwap = Clock::now();
    glfwSwapBuffers(gameWindow);
    const auto presented = Clock::now();

    const double intervalMs =
        hasPreviousPresent ? std::chrono::duration<double, std::milli>(presented - previousPresent).count()
                           : -1;
    const double cpuMs = std::chrono::duration<double, std::milli>(beforeSwap - start).count();
    const double swapMs = std::chrono::duration<double, std::milli>(presented - beforeSwap).count();
    const double pacingWaitMs = WaitUntil(deadline);
    PerformanceLog::Get().Frame(renderer->FrameStats(),
                                intervalMs,
                                cpuMs,
                                pendingUpdateMs,
                                swapMs,
                                pacingWaitMs,
                                renderer->Width(),
                                renderer->Height(),
                                renderer->PostProcessingActive());
    previousPresent = presented;
    hasPreviousPresent = true;
    pendingUpdateMs = 0;
    UpdateFrameStatistics(cpuMs, swapMs);
}

void Shutdown()
{
    monitor.Stop();
    // Destroy GL resources while the GLFW window still owns the current context.
    delete renderer;
    renderer = nullptr;
    if (gameWindow)
    {
        glfwDestroyWindow(gameWindow);
        gameWindow = nullptr;
    }
    glfwTerminate();
    PerformanceLog::Get().Flush();
}
}

int main(int argc, char** argv)
{
    LaunchOptions options;
    bool helpRequested = false;
    if (!ParseArguments(argc, argv, options, helpRequested))
    {
        PrintUsage();
        return 1;
    }
    if (helpRequested)
    {
        PrintUsage();
        return 0;
    }

    PerformanceLog::Get();
    glfwSetErrorCallback(OnGlfwError);
    if (glfwInit() != GLFW_TRUE)
    {
        std::cerr << "GLFW initialization failed. See the error above.\n";
        return 1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);
    gameWindow = glfwCreateWindow(1280, 800, "BaseGames | Living World Prototype", nullptr, nullptr);
    if (!gameWindow)
    {
        std::cerr << "Could not create an OpenGL 3.3 window. See the GLFW errors above.\n";
        glfwTerminate();
        return 1;
    }

    glfwMakeContextCurrent(gameWindow);
    glfwSwapInterval(options.verticalSync ? 1 : 0);

    glewExperimental = GL_TRUE;
    const GLenum glewResult = glewInit();
    // GLEW may probe a legacy enum while initializing a core profile context.
    while (glGetError() != GL_NO_ERROR)
    {
    }
    if (glewResult != GLEW_OK || !GLEW_VERSION_3_3)
    {
        const char* detail = reinterpret_cast<const char*>(glewGetErrorString(glewResult));
        std::cerr << "OpenGL 3.3 is required. GLEW: " << (detail ? detail : "unknown error") << '\n';
        glfwDestroyWindow(gameWindow);
        gameWindow = nullptr;
        glfwTerminate();
        return 1;
    }

    int framebufferWidth = 0;
    int framebufferHeight = 0;
    glfwGetFramebufferSize(gameWindow, &framebufferWidth, &framebufferHeight);
    if (framebufferWidth <= 0 || framebufferHeight <= 0)
    {
        framebufferWidth = 1280;
        framebufferHeight = 800;
    }

    try
    {
        renderer = new Renderer(framebufferWidth, framebufferHeight);
    }
    catch (const std::exception& error)
    {
        std::cerr << "Renderer initialization failed: " << error.what() << '\n';
        Shutdown();
        return 1;
    }
    if (!renderer->IsInitialized())
    {
        std::cerr << "Renderer initialization failed. See the initialization errors above.\n";
        Shutdown();
        return 1;
    }

    glfwSetFramebufferSizeCallback(gameWindow, OnFramebufferResized);
    glfwSetWindowFocusCallback(gameWindow, OnFocusChanged);
    glfwSetKeyCallback(gameWindow, OnKey);
    glfwSetScrollCallback(gameWindow, OnScroll);

    world.Update(0, 0, 0, renderer->Width(), renderer->Height());
    if (options.monitorEnabled)
    {
        if (monitorWorldId.empty())
        {
            monitorWorldId = "world-" + std::to_string(world.Seed());
        }
        monitor.Start(monitorWorldId, options.monitorPort);
    }

    const char* glfwVersion = glfwGetVersionString();
    PerformanceLog::Get().Event("framework",
                                std::string("window=GLFW ") + (glfwVersion ? glfwVersion : "unknown") +
                                    " vsync=" + std::to_string(options.verticalSync) +
                                    " fps_limit=" + std::to_string(options.framesPerSecondLimit));
    PerformanceLog::Get().Event("world",
                                "seed=" + std::to_string(world.Seed()) +
                                    " framebuffer=" + std::to_string(renderer->Width()) + "x" +
                                    std::to_string(renderer->Height()));

    std::cout
        << "BaseGames - Living World Prototype (GLFW)\n"
        << "WASD / arrows: move; auto-aim/fire/pickup; wheel: zoom; E: interact; J: journal.\n"
        << "Tab: select NPC; 1-5: dialogue/trade; N: society inspector; K: toggle PK; F: attack NPC.\n"
        << "V: work at field/hunting ground/ruins, otherwise eat food. R: new life after death / reset "
           "zoom.\n"
        << "Death creates an independent NPC with your name and history. The world continues across lives.\n"
        << "H: postprocess; Esc: close panel/exit. NPC simulation continues while unfocused or minimized.\n"
        << "Performance: console summary every 0.5 seconds; per-frame CSV and mesh events in Diagnostics.\n"
        << "World seed: " << world.Seed() << " (replay with --seed " << world.Seed() << ").\n";

    lastTick = Clock::now();
    nextMonitorSnapshot = lastTick;
    const auto sessionStart = lastTick;
    auto previousPresent = Clock::time_point{};
    bool hasPreviousPresent = false;
    bool lastMinimized = false;
    const auto frameInterval = options.framesPerSecondLimit > 0
                                   ? std::chrono::duration_cast<Clock::duration>(
                                         std::chrono::duration<double>(1.0 / options.framesPerSecondLimit))
                                   : Clock::duration::zero();

    while (!glfwWindowShouldClose(gameWindow))
    {
        glfwPollEvents();
        const auto now = Clock::now();
        const float dt = (std::min)(.05f, std::chrono::duration<float>(now - lastTick).count());
        lastTick = now;

        const bool minimized = glfwGetWindowAttrib(gameWindow, GLFW_ICONIFIED) == GLFW_TRUE ||
                               renderer->Width() <= 0 || renderer->Height() <= 0;
        if (minimized != lastMinimized)
        {
            PerformanceLog::Get().Event("window_state", minimized ? "minimized" : "restored");
            lastMinimized = minimized;
        }

        UpdateWorld(dt, now);

        if (!minimized)
        {
            RenderFrame(now + frameInterval, previousPresent, hasPreviousPresent);
        }

        if (options.benchmarkSeconds > 0 &&
            std::chrono::duration<double>(Clock::now() - sessionStart).count() >= options.benchmarkSeconds)
        {
            glfwSetWindowShouldClose(gameWindow, GLFW_TRUE);
        }

        if (minimized)
        {
            WaitUntil(Clock::now() + std::chrono::milliseconds(50));
        }
    }

    Shutdown();
    return 0;
}

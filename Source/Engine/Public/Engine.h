#pragma once

#include "EngineHeader.h"

#include "CubeString.h"
#include "Event.h"
#include "GAPI.h"
#include "Platform/FileSystem.h"

namespace cube
{
    class Renderer;
    class Scene;

    class Engine
    {
    public:
        Engine() = delete;
        ~Engine() = delete;

        struct EngineInitializeInfo
        {
            int argc;
            const char** argv;
            gapi::GAPIName gapi;
            bool drawImGUI = true;
            // Some platform cannot execute loop logic in the main thread. (Ex. MacOS)
            // So, run initialize and shutdown logic in platform loop function which runs another thread.
            bool runLoopInOtherThread = false;
            bool isInMainThread = true;
        };
        CUBE_ENGINE_EXPORT static void Initialize(const EngineInitializeInfo& initInfo);
        CUBE_ENGINE_EXPORT static void StartLoop();
        CUBE_ENGINE_EXPORT static void Shutdown();

        static bool IsDrawingImGUI() { return mDrawImGUI; }

        static Renderer* GetRenderer() { return mRenderer.get(); }

        CUBE_ENGINE_EXPORT static const platform::FilePath& GetRootDirectoryPath() { return mRootDirectoryPath; }
        static const platform::FilePath& GetResourcesDirectoryPath() { return mResourcesDirectoryPath; }
        CUBE_ENGINE_EXPORT static const platform::FilePath& GetShaderDirectoryPath() { return mShaderDirectoryPath; }

        CUBE_ENGINE_EXPORT static AnsiStringView GetCommandLineParam(AnsiStringView name);
        CUBE_ENGINE_EXPORT static bool GetCommandLineParamBool(AnsiStringView name);

        static Scene* GetScene() { return mScene.get(); }
        static void SetScene(UniquePtr<Scene> scene);

    private:
        static void OnLoop();
        static void OnClosing();
        static void OnResize(Uint32 width, Uint32 height);

        static void LoopImGUI();

        static Uint64 GetNow();

        static void ParseCommandLineArgs(int argc, const char** argv);

        static void SearchAndSetRootDirectory();
        static void SetOtherDirectories();

        static EventFunction<void()> mOnLoopEventFunc;
        static EventFunction<void()> mOnClosingEventFunc;
        static EventFunction<void(Uint32, Uint32)> mOnResizeEventFunc;

        static UniquePtr<Renderer> mRenderer;
        static bool mDrawImGUI;

        static ImGUIContext mImGUIContext;
        static bool mImGUIShowDemoWindow;

        static platform::FilePath mRootDirectoryPath;
        static platform::FilePath mResourcesDirectoryPath;
        static platform::FilePath mShaderDirectoryPath;

        static HashMap<AnsiString, AnsiString> mCommandLineArgs;

        static Uint64 mStartTime;
        static Uint64 mLastTime;
        static Uint64 mCurrentTime;

        static Uint32 mLoopCount;

        static UniquePtr<Scene> mScene;
    };
} // namespace cube

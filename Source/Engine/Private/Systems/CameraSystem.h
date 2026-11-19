#pragma once

#include "EngineHeader.h"

#include "Event.h"
#include "Platform/Platform.h"
#include "Vector.h"

namespace cube
{
    class Renderer;
    class RenderView;

    enum class MouseButton;
    enum class KeyCode;

    enum class CameraMovementMode
    {
        Preview,
    };

    class CameraSystem
    {
    public:
        CameraSystem() = delete;
        ~CameraSystem() = delete;

        static void Initialize();
        static void Shutdown();

        static void OnLoop(double deltaTime);
        static void OnLoopImGUIContent();
        static void OnResize(Uint32 width, Uint32 height);

    private:
        static void Reset();

        static SharedPtr<RenderView> mRenderView;

        static EventFunction<void(KeyCode)> mKeyDownEventFunc;
        static EventFunction<void(KeyCode)> mKeyUpEventFunc;
        static EventFunction<void(MouseButton)> mMouseDownEventFunc;
        static EventFunction<void(MouseButton)> mMouseUpEventFunc;
        static EventFunction<void(Int32, Int32)> mMousePositionEventFunc;
        static EventFunction<void(int)> mMouseWheelEventFunc;
        static EventFunction<void(platform::WindowActivatedState)> mWindowActivateEventFunc;

        static bool mIsForwardKeyPressed;
        static bool mIsBackwardKeyPressed;
        static bool mIsLeftKeyPressed;
        static bool mIsRightKeyPressed;
        static bool mIsUpKeyPressed;
        static bool mIsDownKeyPressed;
        static float mMovementSpeed;

        static bool mIsLeftMousePressed;
        static bool mIsRightMousePressed;
        static bool mIsMouseMoved;
        static Int2 mLastMousePos;
        static Int2 mCurrentMousePos;
        static bool mIsMouseLocked;
        static Int2 mLockedMousePos;
        static float mMouseSpeed;

        static bool mIsMouseWheelMoved;
        static int mMouseWheelDelta;
    };
} // namespace cube

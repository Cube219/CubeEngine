#include "CameraSystem.h"

#include "imguizmo_quat/imGuIZMOquat.h"

#include "imgui.h"

#include "Engine.h"
#include "MatrixUtility.h"
#include "Platform/Platform.h"
#include "Renderer/Renderer.h"
#include "Renderer/RenderView.h"

namespace cube
{
    SharedPtr<RenderView> CameraSystem::mRenderView;

    EventFunction<void(KeyCode)> CameraSystem::mKeyDownEventFunc;
    EventFunction<void(KeyCode)> CameraSystem::mKeyUpEventFunc;
    EventFunction<void(MouseButton)> CameraSystem::mMouseDownEventFunc;
    EventFunction<void(MouseButton)> CameraSystem::mMouseUpEventFunc;
    EventFunction<void(Int32, Int32)> CameraSystem::mMousePositionEventFunc;
    EventFunction<void(int)> CameraSystem::mMouseWheelEventFunc;
    EventFunction<void(platform::WindowActivatedState)> CameraSystem::mWindowActivateEventFunc;

    bool CameraSystem::mIsForwardKeyPressed = false;
    bool CameraSystem::mIsBackwardKeyPressed = false;
    bool CameraSystem::mIsLeftKeyPressed = false;
    bool CameraSystem::mIsRightKeyPressed = false;
    bool CameraSystem::mIsUpKeyPressed = false;
    bool CameraSystem::mIsDownKeyPressed = false;
    float CameraSystem::mMovementSpeed = 5.0f;

    bool CameraSystem::mIsLeftMousePressed;
    bool CameraSystem::mIsRightMousePressed;
    bool CameraSystem::mIsMouseMoved;
    Int2 CameraSystem::mLastMousePos;
    Int2 CameraSystem::mCurrentMousePos;
    bool CameraSystem::mIsMouseLocked = false;
    Int2 CameraSystem::mLockedMousePos;
    float CameraSystem::mMouseSpeed = 3.0f;

    bool CameraSystem::mIsMouseWheelMoved;
    int CameraSystem::mMouseWheelDelta;

    void CameraSystem::Initialize()
    {
        mKeyDownEventFunc = platform::Platform::GetKeyDownEvent().AddListener([](KeyCode keyCode)
        {
            switch (keyCode)
            {
            case KeyCode::W:
                mIsForwardKeyPressed = true;
                break;
            case KeyCode::S:
                mIsBackwardKeyPressed = true;
                break;
            case KeyCode::A:
                mIsLeftKeyPressed = true;
                break;
            case KeyCode::D:
                mIsRightKeyPressed = true;
                break;
            case KeyCode::Q:
                mIsDownKeyPressed = true;
                break;
            case KeyCode::E:
                mIsUpKeyPressed = true;
                break;
            default:
                break;
            }
        });
        mKeyUpEventFunc = platform::Platform::GetKeyUpEvent().AddListener([](KeyCode keyCode)
        {
            switch (keyCode)
            {
            case KeyCode::W:
                mIsForwardKeyPressed = false;
                break;
            case KeyCode::S:
                mIsBackwardKeyPressed = false;
                break;
            case KeyCode::A:
                mIsLeftKeyPressed = false;
                break;
            case KeyCode::D:
                mIsRightKeyPressed = false;
                break;
            case KeyCode::Q:
                mIsDownKeyPressed = false;
                break;
            case KeyCode::E:
                mIsUpKeyPressed = false;
                break;
            default:
                break;
            }
        });
        mMouseDownEventFunc = platform::Platform::GetMouseDownEvent().AddListener([](MouseButton mouseButton)
        {
            if (Engine::IsDrawingImGUI() && ImGui::GetIO().WantCaptureMouse)
            {
                return;
            }
            switch (mouseButton)
            {
            case MouseButton::Left:
                mIsLeftMousePressed = true;
                break;
            case MouseButton::Right:
                mIsRightMousePressed = true;
                break;
            default:
                break;
            }
        });
        mMouseUpEventFunc = platform::Platform::GetMouseUpEvent().AddListener([](MouseButton mouseButton)
        {
            switch (mouseButton)
            {
            case MouseButton::Left:
                mIsLeftMousePressed = false;
                break;
            case MouseButton::Right:
                mIsRightMousePressed = false;
                break;
            default:
                break;
            }
        });
        mMousePositionEventFunc = platform::Platform::GetMousePositionEvent().AddListener([](Int32 x, Int32 y)
        {
            if (mCurrentMousePos == Int2{ x, y })
            {
                return;
            }
            mIsMouseMoved = true;

            mLastMousePos = mCurrentMousePos;
            mCurrentMousePos = { x, y };
        });
        mMouseWheelEventFunc = platform::Platform::GetMouseWheelEvent().AddListener([](int delta)
        {
            if (Engine::IsDrawingImGUI() && ImGui::GetIO().WantCaptureMouse)
            {
                return;
            }
            mIsMouseWheelMoved = true;

            mMouseWheelDelta = delta;
        });
        mWindowActivateEventFunc = platform::Platform::GetActivatedEvent().AddListener([](platform::WindowActivatedState state)
        {
            if (state == platform::WindowActivatedState::Inactive)
            {
                mIsForwardKeyPressed = false;
                mIsBackwardKeyPressed = false;
                mIsLeftKeyPressed = false;
                mIsRightKeyPressed = false;
                mIsUpKeyPressed = false;
                mIsDownKeyPressed = false;
                mIsLeftMousePressed = false;
                mIsRightMousePressed = false;
            }
        });

        mRenderView = std::make_shared<RenderView>(RenderViewCreateInfo{
            .width = static_cast<float>(platform::Platform::GetWindowWidth()),
            .height = static_cast<float>(platform::Platform::GetWindowHeight()),
        });
        if (Renderer* renderer = Engine::GetRenderer())
        {
            renderer->AddRenderView(mRenderView);
        }

        Reset();
    }

    void CameraSystem::Shutdown()
    {
        if (Renderer* renderer = Engine::GetRenderer())
        {
            renderer->RemoveRenderView(mRenderView);
        }
        mRenderView = nullptr;

        platform::Platform::GetActivatedEvent().RemoveListener(mWindowActivateEventFunc);
        platform::Platform::GetMouseWheelEvent().RemoveListener(mMouseWheelEventFunc);
        platform::Platform::GetMousePositionEvent().RemoveListener(mMousePositionEventFunc);
        platform::Platform::GetMouseUpEvent().RemoveListener(mMouseUpEventFunc);
        platform::Platform::GetMouseDownEvent().RemoveListener(mMouseDownEventFunc);
        platform::Platform::GetKeyUpEvent().RemoveListener(mKeyUpEventFunc);
        platform::Platform::GetKeyDownEvent().RemoveListener(mKeyDownEventFunc);
    }

    void CameraSystem::OnLoop(double deltaTime)
    {
        Vector3 position = mRenderView->GetPosition();
        Float3 rotation = mRenderView->GetRotation();
        Vector3 direction = mRenderView->GetDirection();

        { // Keyboard
            float forwardDelta = (mIsForwardKeyPressed ? 1.0f : 0.0f) + (mIsBackwardKeyPressed ? -1.0f : 0.0f);
            float rightDelta = (mIsLeftKeyPressed ? -1.0f : 0.0f) + (mIsRightKeyPressed ? 1.0f : 0.0f);
            float upDelta = (mIsUpKeyPressed ? 1.0f : 0.0f) + (mIsDownKeyPressed ? -1.0f : 0.0f);

            Vector3 up = Vector3(0.0f, 1.0f, 0.0f);
            Vector3 right = Vector3::Cross(direction, up);
            Vector3 forward = direction;

            Vector3 delta = (forward * forwardDelta) + (right * rightDelta) + (up * upDelta);
            if (Vector3(delta.Length()).GetFloat3().x > 0)
            {
                delta.Normalize();
            }
            delta *= static_cast<double>(mMovementSpeed) * deltaTime;

            position += delta;
        }
        { // Mouse
            if (mIsRightMousePressed && !mIsMouseLocked)
            {
                mLockedMousePos = mCurrentMousePos;
                platform::Platform::HideCursor();
            }
            else if (!mIsRightMousePressed && mIsMouseLocked)
            {
                platform::Platform::ShowCursor();
            }
            mIsMouseLocked = mIsRightMousePressed;

            if (mIsMouseLocked && mIsMouseMoved)
            {
                Int2 delta = mCurrentMousePos - mLockedMousePos;

                float scaledMouseSpeed = mMouseSpeed * 0.02f;
                rotation.x = Math::Max(-89.9f, Math::Min(89.9f, rotation.x - static_cast<float>(delta.y) * scaledMouseSpeed));
                rotation.y = rotation.y - static_cast<float>(delta.x) * scaledMouseSpeed;

                platform::Platform::MoveCursor(mLockedMousePos.x, mLockedMousePos.y);
                mIsMouseMoved = false;
            }

            if (mIsMouseWheelMoved)
            {
                position += direction * static_cast<double>(mMouseWheelDelta) * deltaTime;

                mIsMouseWheelMoved = false;
            }
        }

        mRenderView->SetPosition(position);
        mRenderView->SetRotation(rotation);
    }

    void CameraSystem::OnLoopImGUIContent()
    {
        // Position
        {
            Float3 position = mRenderView->GetPosition().GetFloat3();
            float positionFloat[3] = { position.x, position.y, position.z };

            ImGui::DragFloat3("Position", positionFloat, 0.1f);

            mRenderView->SetPosition(Vector3(positionFloat[0], positionFloat[1], positionFloat[2]));
        }

        // Rotation
        {
            Float3 rotation = mRenderView->GetRotation();
            float rotationFloat[3] = { rotation.x, rotation.y, rotation.z };

            ImGui::DragFloat3("Rotation", rotationFloat, 0.1f);

            rotation.x = Math::Max(-89.9f, Math::Min(89.9f, rotationFloat[0]));
            rotation.y = rotationFloat[1];
            rotation.z = rotationFloat[2];
            mRenderView->SetRotation(rotation);

            Float3 direction = mRenderView->GetDirection().GetFloat3();
            ImGui::PushItemFlag(ImGuiItemFlags_ReadOnly, true);

            vec3 directionVec3 = { -direction.x, -direction.y, -direction.z };
            imguiGizmo::resizeAxesOf({ 0.7f, 0.8f, 0.8f });
            imguiGizmo::setDirectionColor(ImVec4(0.0f, 1.0f, 1.0f, 1.0f));
            ImGui::gizmo3D("##Direction Vector", directionVec3);
            imguiGizmo::restoreAxesSize();
            imguiGizmo::restoreDirectionColor();

            Matrix rotationMatrix = MatrixUtility::GetRotationXYZ(Math::Deg2Rad(rotation.x), Math::Deg2Rad(rotation.y), Math::Deg2Rad(rotation.z));
            Matrix rotationMatrixT = rotationMatrix.Transposed();
            Float3 row0 = Vector3(rotationMatrixT.GetRow(0)).GetFloat3();
            Float3 row1 = Vector3(rotationMatrixT.GetRow(1)).GetFloat3();
            Float3 row2 = Vector3(rotationMatrixT.GetRow(2)).GetFloat3();
            quat qRotation = quat(mat3(
                row0.x, row0.y, row0.z,
                row1.x, row1.y, row1.z,
                row2.x, row2.y, row2.z)
            );
            imguiGizmo::resizeAxesOf({ 1.0f, 1.8f, 1.5f });
            imguiGizmo::resizeSolidOf(1.5f);
            ImGui::SameLine();
            ImGui::gizmo3D("##gizmo1", qRotation);
            imguiGizmo::restoreAxesSize();
            imguiGizmo::restoreSolidSize();

            ImGui::PopItemFlag();
        }

        // FOV, near, far
        {
            float fov = mRenderView->GetFOV();
            ImGui::DragFloat("FOV", &fov, 0.5f);
            mRenderView->SetFOV(fov);

            float nearFar[2] = { mRenderView->GetNear(), mRenderView->GetFar() };
            ImGui::DragFloat2("Near/Far", nearFar, 0.5f);
            mRenderView->SetNear(nearFar[0]);
            mRenderView->SetFar(nearFar[1]);
        }

        // Speed and reset
        ImGui::NewLine();
        ImGui::SliderFloat("Speed", &mMovementSpeed, 0.5f, 100.0f);
        ImGui::SliderFloat("Mouse Speed", &mMouseSpeed, 0.5f, 10.0f);

        ImGui::NewLine();
        if (ImGui::Button("Reset"))
        {
            Reset();
        }
    }

    void CameraSystem::OnResize(Uint32 width, Uint32 height)
    {
        mRenderView->SetWidth(static_cast<float>(width));
        mRenderView->SetHeight(static_cast<float>(height));
    }

    void CameraSystem::Reset()
    {
        mRenderView->SetPosition(Vector3(10.0f, 10.0f, 10.0f));
        mRenderView->SetRotation(Float3(-30.0f, 45.0f, 0.0f));
    }
} // namespace cube

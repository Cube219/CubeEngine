#pragma once

#include "EngineHeader.h"

#include "Matrix.h"
#include "RenderCore/ShaderParameter.h"
#include "Vector.h"

namespace cube
{
    class RGBuilder;

    struct RenderViewCreateInfo
    {
        Vector3 position = { 0.0f, 0.0f, 0.0f };

        // Rotation in degrees. (x: pitch, y: yaw, z: roll)
        Float3 rotation = { 0.0f, 0.0f, 0.0f };

        Uint32 width;
        Uint32 height;
        float fov = 90.0f;

        float nearPlane = 0.1f;
        float farPlane = 10000.0f;
    };

    class RenderView
    {
    public:
        RenderView(const RenderViewCreateInfo& createInfo);
        ~RenderView();

        Vector3 GetPosition() const { return mPosition; }
        Float3 GetRotation() const { return mRotation; }

        Vector3 GetDirection();

        Uint32 GetWidth() const { return mWidth; }
        Uint32 GetHeight() const { return mHeight; }
        float GetFOV() const { return mFOV; }

        float GetNear() const { return mNear; }
        float GetFar() const { return mFar; }

        const Matrix& GetViewMatrix();
        const Matrix& GetInverseViewMatrix();
        const Matrix& GetProjectionMatrix();
        const Matrix& GetInverseProjectionMatrix();
        const Matrix& GetViewProjectionMatrix();
        const Matrix& GetInverseViewProjectionMatrix();

        void SetPosition(Vector3 position);
        void SetRotation(Float3 rotation);

        void SetWidth(Uint32 width);
        void SetHeight(Uint32 height);
        void SetFOV(float fov);

        void SetNear(float nearPlane);
        void SetFar(float farPlane);

        void SetViewShaderParameterList(RGBuilder& builder);

    private:
        void UpdateViewMatrix();
        void UpdateProjectionMatrix();
        void UpdateViewProjectionMatrix();

        Vector3 mPosition;
        bool mDirtyRotation;

        // In degrees. (x: pitch, y: yaw, z: roll)
        Float3 mRotation;
        Matrix mRotationMatrix;
        Vector3 mDirection;

        Uint32 mWidth;
        Uint32 mHeight;
        float mFOV;

        float mNear;
        float mFar;

        bool mDirtyViewMatrix;
        Matrix mViewMatrix;
        Matrix mInverseViewMatrix;
        bool mDirtyProjectionMatrix;
        Matrix mProjectionMatrix;
        Matrix mInverseProjectionMatrix;
        bool mDirtyViewProjectionMatrix;
        Matrix mViewProjectionMatrix;
        Matrix mInverseViewProjectionMatrix;
    };
} // namespace cube

#include "RenderView.h"

#include "Logger.h"
#include "MatrixUtility.h"
#include "RenderCore/RenderGraph.h"
#include "RenderCore/RenderGraphTypes.h"

namespace cube
{
    class ViewShaderParameterList : public ShaderParameterList
    {
        CUBE_BEGIN_SHADER_PARAMETER_LIST(ViewShaderParameterList)
            CUBE_SHADER_PARAMETER(Vector3, viewPosition)
            CUBE_SHADER_PARAMETER(Float4, viewSizeAndInvSize)
            CUBE_SHADER_PARAMETER(Matrix, worldToClip)
            CUBE_SHADER_PARAMETER(Matrix, clipToWorld)
            CUBE_END_SHADER_PARAMETER_LIST
    };
    CUBE_REGISTER_SHADER_PARAMETER_LIST(ViewShaderParameterList);

    RenderView::RenderView(const RenderViewCreateInfo& createInfo)
    {
        mPosition = createInfo.position;
        mRotation = createInfo.rotation;

        mWidth = createInfo.width;
        mHeight = createInfo.height;

        mFOV = createInfo.fov;

        mNear = createInfo.nearPlane;
        mFar = createInfo.farPlane;

        mDirtyRotation = true;
        mDirtyViewMatrix = true;
        mDirtyProjectionMatrix = true;
        mDirtyViewProjectionMatrix = true;
    }

    RenderView::~RenderView()
    {
    }

    Vector3 RenderView::GetDirection()
    {
        UpdateViewMatrix();

        return mDirection;
    }

    const Matrix& RenderView::GetViewMatrix()
    {
        UpdateViewMatrix();

        return mViewMatrix;
    }

    const Matrix& RenderView::GetInverseViewMatrix()
    {
        UpdateViewMatrix();

        return mInverseViewMatrix;
    }

    const Matrix& RenderView::GetProjectionMatrix()
    {
        UpdateProjectionMatrix();

        return mProjectionMatrix;
    }

    const Matrix& RenderView::GetInverseProjectionMatrix()
    {
        UpdateProjectionMatrix();

        return mInverseProjectionMatrix;
    }

    const Matrix& RenderView::GetViewProjectionMatrix()
    {
        UpdateViewProjectionMatrix();

        return mViewProjectionMatrix;
    }

    const Matrix& RenderView::GetInverseViewProjectionMatrix()
    {
        UpdateViewProjectionMatrix();

        return mInverseViewProjectionMatrix;
    }

    void RenderView::SetPosition(Vector3 position)
    {
        if (mPosition != position)
        {
            mPosition = position;
            mDirtyViewMatrix = true;
        }
    }

    void RenderView::SetRotation(Float3 rotation)
    {
        if (mRotation != rotation)
        {
            mRotation = rotation;
            mDirtyRotation = true;
            mDirtyViewMatrix = true;
        }
    }

    void RenderView::SetWidth(Uint32 width)
    {
        if (mWidth != width)
        {
            mWidth = width;
            mDirtyProjectionMatrix = true;
        }
    }

    void RenderView::SetHeight(Uint32 height)
    {
        if (mHeight != height)
        {
            mHeight = height;
            mDirtyProjectionMatrix = true;
        }
    }

    void RenderView::SetFOV(float fov)
    {
        if (mFOV != fov)
        {
            mFOV = fov;
            mDirtyProjectionMatrix = true;
        }
    }

    void RenderView::SetNear(float nearPlane)
    {
        if (mNear != nearPlane)
        {
            mNear = nearPlane;
            mDirtyProjectionMatrix = true;
        }
    }

    void RenderView::SetFar(float farPlane)
    {
        if (mFar != farPlane)
        {
            mFar = farPlane;
            mDirtyProjectionMatrix = true;
        }
    }

    void RenderView::SetViewShaderParameterList(RGBuilder& builder)
    {
        RGShaderParameterListHandle<ViewShaderParameterList> viewShaderParameterList = builder.CreateShaderParameterList<ViewShaderParameterList>();
        viewShaderParameterList->viewPosition = mPosition;
        viewShaderParameterList->viewSizeAndInvSize = Float4(mWidth, mHeight, 1.0f / mWidth, 1.0f / mHeight);
        viewShaderParameterList->worldToClip = GetViewProjectionMatrix();
        viewShaderParameterList->clipToWorld = GetInverseViewProjectionMatrix();
        builder.BindGlobalShaderParameterList(viewShaderParameterList);
    }

    void RenderView::UpdateViewMatrix()
    {
        if (mDirtyViewMatrix)
        {
            if (mDirtyRotation)
            {
                mRotationMatrix = MatrixUtility::GetRotationXYZ(
                    Math::Deg2Rad(mRotation.x), Math::Deg2Rad(mRotation.y), Math::Deg2Rad(mRotation.z));
                mDirtyRotation = false;
            }
            mDirection = Vector3(Vector4(0.0f, 0.0f, -1.0f, 0.0f) * mRotationMatrix);

            mViewMatrix = MatrixUtility::GetLookAt(mPosition, mPosition + mDirection, Vector3(0.0f, 1.0f, 0.0f));
            mInverseViewMatrix = mViewMatrix.AffineInversed();

            mDirtyViewMatrix = false;

            mDirtyViewProjectionMatrix = true;
        }
    }

    void RenderView::UpdateProjectionMatrix()
    {
        if (mDirtyProjectionMatrix)
        {
            const float aspectRatio = static_cast<float>(mWidth) / mHeight;
            // Use reverse Z.
            mProjectionMatrix = MatrixUtility::GetPerspectiveFov(Math::Deg2Rad(mFOV * 0.5f), aspectRatio, mFar, mNear);

            mDirtyProjectionMatrix = false;

            mDirtyViewProjectionMatrix = true;
        }
    }

    void RenderView::UpdateViewProjectionMatrix()
    {
        UpdateViewMatrix();
        UpdateProjectionMatrix();

        if (mDirtyViewProjectionMatrix)
        {
            mViewProjectionMatrix = mViewMatrix * mProjectionMatrix;
            mInverseViewProjectionMatrix = mViewProjectionMatrix.Inversed();

            mDirtyViewProjectionMatrix = false;
        }
    }
} // namespace cube

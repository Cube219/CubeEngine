#include "RenderView.h"

#include "Logger.h"
#include "MatrixUtility.h"

namespace cube
{
    RenderView::RenderView(const RenderViewCreateInfo& createInfo)
    {
        mPosition = createInfo.position;
        mRotation = createInfo.rotation;

        mWidth = createInfo.width;
        mHeight = createInfo.height;

        mFOV = createInfo.fov;

        mNear = createInfo.near;
        mFar = createInfo.far;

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

    void RenderView::SetWidth(float width)
    {
        if (mWidth != width)
        {
            mWidth = width;
            mDirtyProjectionMatrix = true;
        }
    }

    void RenderView::SetHeight(float height)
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

    void RenderView::SetNear(float near)
    {
        if (mNear != near)
        {
            mNear = near;
            mDirtyProjectionMatrix = true;
        }
    }

    void RenderView::SetFar(float far)
    {
        if (mFar != far)
        {
            mFar = far;
            mDirtyProjectionMatrix = true;
        }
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
            const float aspectRatio = mWidth / mHeight;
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

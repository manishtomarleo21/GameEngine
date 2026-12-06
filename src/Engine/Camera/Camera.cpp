#include "Engine/Camera/Camera.h"
#include <algorithm>

void Camera::SetPosition(float x, float y){
    m_X = x;
    m_Y = y;
}

void Camera::Move(float dx, float dy) {
    m_X += dx;
    m_Y += dy;
}

void Camera::SetBounds(float minX, float minY, float maxX, float maxY) {
    m_MinX = minX;
    m_MinY = minY;
    m_MaxX = maxX;
    m_MaxY = maxY;
}

void Camera::ClampToBounds(float windowWidth, float windowHeight) {
    if (!m_BoundsEnabled) return;

    // Camera position is top-left of the view
    float maxCamX = std::max(m_MinX, m_MaxX - windowWidth);
    float maxCamY = std::max(m_MinY, m_MaxY - windowHeight);

    m_X = m_HorizontalBoundsEnabled
        ? std::clamp(m_X, m_MinX, maxCamX)
        : std::max(m_X, m_MinX);
    m_Y = std::clamp(m_Y, m_MinY, maxCamY);
}

void Camera::Follow(float targetX, float targetY, float windowWidth, float windowHeight, float deltaTime) {
    // Keep the player within a horizontal dead zone until they cross either edge.
    constexpr float leftDeadZone = 0.35f;
    constexpr float rightDeadZone = 0.65f;
    float leftFollowLineX = m_X + windowWidth * leftDeadZone;
    float rightFollowLineX = m_X + windowWidth * rightDeadZone;
    float desiredX = m_X;
    if (targetX < leftFollowLineX) {
        desiredX = targetX - windowWidth * leftDeadZone;
    } else if (targetX > rightFollowLineX) {
        desiredX = targetX - windowWidth * rightDeadZone;
    }
    float desiredY = targetY - windowHeight / 2.0f;

    // Smoothly move towards the desired position (lerp)
    float interpolation = std::clamp(m_SmoothSpeed * deltaTime, 0.0f, 1.0f);
    m_X += (desiredX - m_X) * interpolation;
    m_Y += (desiredY - m_Y) * interpolation;

    ClampToBounds(windowWidth, windowHeight);
}
#include "cursor_interaction.h"
#include <cmath>
#include <algorithm>

namespace cato {

CursorInteractionController::CursorInteractionController() {
    m_mode = CursorMode::LookAtCursor; // Default per requirements!
    m_followDistance = 110.0f;
    m_target.distance = 9999.0f;
    m_target.lookDx = 0.0f;
    m_target.lookDy = 0.0f;
    m_target.isNearby = false;
    m_target.isMovingFast = false;
}

void CursorInteractionController::update(uint64_t tick, float catX, float catY, float catW, float catH) {
    (void)tick;
    if (m_mode == CursorMode::Disabled) {
        m_target.isNearby = false;
        m_target.lookDx = 0.0f;
        m_target.lookDy = 0.0f;
        m_target.distance = 9999.0f;
        return;
    }

    POINT pt;
    if (!GetCursorPos(&pt)) return;

    if (!m_hasLastCursorPos) {
        m_lastCursorPos = pt;
        m_hasLastCursorPos = true;
    }

    // Calculate cursor movement speed
    float moveDx = (float)(pt.x - m_lastCursorPos.x);
    float moveDy = (float)(pt.y - m_lastCursorPos.y);
    m_cursorSpeed = std::sqrt(moveDx * moveDx + moveDy * moveDy);
    m_lastCursorPos = pt;
    m_target.isMovingFast = (m_cursorSpeed > 18.0f);

    m_target.x = (float)pt.x;
    m_target.y = (float)pt.y;
    m_target.vx = moveDx;
    m_target.vy = moveDy;
    m_target.speed = m_cursorSpeed;

    float catCenterX = catX + catW * 0.5f;
    float catEyeY = catY + catH * 0.35f;

    float dx = (float)pt.x - catCenterX;
    float dy = (float)pt.y - catEyeY;
    float dist = std::sqrt(dx * dx + dy * dy);

    m_target.distance = dist;

    // Responsive interaction across high-resolution / multi-monitor desktops
    m_target.isNearby = (dist < 4000.0f);
    m_target.lookDx = std::clamp((dx / 120.0f) * m_sensitivity, -1.0f, 1.0f);
    m_target.lookDy = std::clamp((dy / 90.0f) * m_sensitivity, -1.0f, 1.0f);
}

float CursorInteractionController::calculateFollowVelocity(float catX, float currentSpeedMultiplier) const {
    if (!m_target.isNearby) return 0.0f;

    float dx = m_target.x - catX;
    float absDistX = std::abs(dx);

    if (m_mode == CursorMode::FollowCursor) {
        if (absDistX > m_followDistance) {
            float baseVel = (dx > 0.0f) ? 2.5f : -2.5f;
            return baseVel * currentSpeedMultiplier;
        }
    } else if (m_mode == CursorMode::PlayfulChase) {
        if (absDistX > m_followDistance * 0.60f) {
            float baseVel = (dx > 0.0f) ? 5.2f : -5.2f;
            return baseVel * currentSpeedMultiplier;
        }
    } else if (m_mode == CursorMode::InstantTrack) {
        if (absDistX > 20.0f) {
            float baseVel = std::clamp(dx * 0.25f, -32.0f, 32.0f);
            return baseVel * currentSpeedMultiplier;
        }
    }
    return 0.0f;
}

bool CursorInteractionController::shouldTriggerCurious() const {
    return m_mode != CursorMode::Disabled && m_target.isNearby && m_target.distance < 140.0f;
}

bool CursorInteractionController::shouldTriggerChase() const {
    return (m_mode == CursorMode::PlayfulChase || m_mode == CursorMode::FollowCursor || m_mode == CursorMode::InstantTrack) &&
           m_target.isNearby && m_target.isMovingFast;
}

} // namespace cato

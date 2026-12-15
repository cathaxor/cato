#pragma once
#include <windows.h>
#include <cstdint>

namespace cato {

enum class CursorMode {
    Disabled = 0,
    LookAtCursor = 1, // Default!
    FollowCursor = 2,
    PlayfulChase = 3,
    InstantTrack = 4  // Full Instant Tracking!
};

struct CursorTarget {
    float x = 0.0f;
    float y = 0.0f;
    float vx = 0.0f;          // Cursor movement velocity X (pixels/frame)
    float vy = 0.0f;          // Cursor movement velocity Y (pixels/frame)
    float speed = 0.0f;       // Instantaneous cursor speed
    float distance = 9999.0f;
    float lookDx = 0.0f;      // Horizontal look normalized [-1.0f, 1.0f]
    float lookDy = 0.0f;      // Vertical look normalized [-1.0f, 1.0f]
    bool isNearby = false;    // Within active interaction distance
    bool isMovingFast = false;
};

class CursorInteractionController {
public:
    CursorInteractionController();

    void update(uint64_t tick, float catX, float catY, float catW, float catH);

    CursorMode getMode() const { return m_mode; }
    void setMode(CursorMode mode) { m_mode = mode; }

    const CursorTarget& getTarget() const { return m_target; }
    float getFollowDistance() const { return m_followDistance; }
    void setFollowDistance(float dist) { m_followDistance = dist; }

    float getSensitivity() const { return m_sensitivity; }
    void setSensitivity(float s) { m_sensitivity = (s >= 0.2f && s <= 4.0f) ? s : 1.0f; }

    float calculateFollowVelocity(float catX, float currentSpeedMultiplier) const;

    bool shouldTriggerCurious() const;
    bool shouldTriggerChase() const;

private:
    CursorMode m_mode = CursorMode::LookAtCursor; // Default per requirements!
    CursorTarget m_target;
    float m_followDistance = 110.0f; // Safe distance so cursor is never blocked
    float m_sensitivity = 1.0f;
    POINT m_lastCursorPos = {0, 0};
    bool m_hasLastCursorPos = false;
    float m_cursorSpeed = 0.0f;
};

} // namespace cato

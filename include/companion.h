#pragma once
#include "cat_graphics.h"
#include "config.h"
#include <windows.h>

namespace cato {

struct DesktopBounds {
    float left;          // Active monitor work area left
    float top;           // Active monitor work area top
    float right;         // Active monitor work area right
    float bottom;        // Active monitor work area bottom

    float virtualLeft;   // Total virtual desktop screen left (spanning all monitors)
    float virtualTop;    // Total virtual desktop screen top
    float virtualRight;  // Total virtual desktop screen right
    float virtualBottom; // Total virtual desktop screen bottom
    bool isMultiMonitor; // True if multiple monitors are connected

    DesktopBounds(float l = 0, float t = 0, float r = 1920, float b = 1040,
                  float vl = 0, float vt = 0, float vr = 1920, float vb = 1040, bool multi = false)
        : left(l), top(t), right(r), bottom(b),
          virtualLeft(vl), virtualTop(vt), virtualRight(vr), virtualBottom(vb), isMultiMonitor(multi) {}
};

enum class ParachutePhase {
    None = 0,
    CrouchPrep,
    LeapUpward,
    Deploying,
    Gliding,
    Landing
};

class Companion {
public:
    static const int BASE_WIDTH = 48;
    static const int BASE_HEIGHT = 64;

    static DesktopBounds queryDesktopBounds(POINT catPt);
    static float getDesktopFloorAt(float x, float catH, float refY = 500.0f);

    Companion(DesktopBounds bounds, float scale, PetMode mode, MovementMode movMode);

    void setMode(PetMode mode);
    void setMovementMode(MovementMode mode);
    void setScale(float scale);

    void jump();
    void run();
    void walkLeft();
    void walkRight();
    void scratch();
    void groom();
    void play();
    void sleep();
    void idle();
    void pet();
    void startHover();
    void endHover();
    void startParachuteJump(bool force = false);
    void followTarget(float targetX, float targetY, bool isRunning, float stopDistance, float speedMult, bool isInstant = false, float cursorVx = 0.0f, float cursorVy = 0.0f);

    void approachWindow(HWND hwnd, float targetX, float targetY, float winLeft = 0.0f, float winRight = 0.0f, float winTop = 0.0f, float winBottom = 0.0f);
    void updatePerchedWindowBounds(HWND hwnd, float targetX, float targetY, float winLeft, float winRight, float winTop, float winBottom);
    void leaveWindow();
    void parachuteFromClosedWindow();

    void update(uint64_t tick, const DesktopBounds& bounds);

    // State getters
    float getX() const { return m_x; }
    float getY() const { return m_y; }
    void setX(float x) { m_x = x; }
    void setY(float y) { m_y = y; }
    float getVy() const { return m_vy; }
    float getScale() const { return m_scale; }
    AnimState getState() const { return m_state; }
    FacingDirection getDirection() const { return m_dir; }
    void setDirection(FacingDirection dir) { m_dir = dir; }
    PetMode getMode() const { return m_mode; }
    MovementMode getMovementMode() const { return m_movementMode; }
    bool isGrounded() const { return m_isGrounded; }
    bool isDragged() const { return m_isDragged; }
    void setDragged(bool d) {
        m_isDragged = d;
        if (!d) {
            m_vy = 0.0f;
            m_vx = 0.0f;
            m_isGrounded = false;
            m_state = AnimState::Falling;
            m_stateTimer = 30;
        }
    }
    HWND getSittingWindow() const { return m_sittingWindow; }
    HWND getClimbTargetHwnd() const { return m_climbTargetHwnd; }
    bool isPerchedOnWindow() const {
        return m_sittingWindow != NULL && (m_state == AnimState::Perched || m_state == AnimState::Sit || m_state == AnimState::Groom || m_state == AnimState::Scratch || m_state == AnimState::Sleep);
    }
    bool isClimbingOrApproaching() const {
        return m_state == AnimState::ApproachingWindow || m_state == AnimState::Climbing || (m_sittingWindow != NULL && m_state == AnimState::Walk) || m_state == AnimState::Land;
    }
    bool isParachuting() const {
        return m_state == AnimState::ParachuteJump;
    }
    bool isTrackingCursor() const {
        return m_cursorTrackingTimer > 0;
    }
    ParachutePhase getParachutePhase() const {
        return m_parachutePhase;
    }
    bool isParachuteLandingOnFloor() const {
        return m_parachuteTargetFloor;
    }

    int getRenderWidth() const { return (int)(BASE_WIDTH * m_scale); }
    int getRenderHeight() const { return (int)(BASE_HEIGHT * m_scale); }

    float getSpeedMultiplier() const { return m_speedMultiplier; }
    void setSpeedMultiplier(float mult) { m_speedMultiplier = (mult >= 0.2f && mult <= 5.0f) ? mult : 1.0f; }

    float getRoamFrequency() const { return m_roamFrequency; }
    void setRoamFrequency(float freq) { m_roamFrequency = (freq >= 0.2f && freq <= 5.0f) ? freq : 1.0f; }

    float getJumpFrequency() const { return m_jumpFrequency; }
    void setJumpFrequency(float freq) { m_jumpFrequency = (freq >= 0.2f && freq <= 5.0f) ? freq : 1.0f; }

    float getIdleDurationMultiplier() const { return m_idleDurationMultiplier; }
    void setIdleDurationMultiplier(float mult) { m_idleDurationMultiplier = (mult >= 0.2f && mult <= 5.0f) ? mult : 1.0f; }

    bool isAutonomousEnabled() const { return m_autonomousEnabled; }
    void setAutonomousEnabled(bool en) { m_autonomousEnabled = en; }

    bool isRandomActivitiesEnabled() const { return m_randomActivitiesEnabled; }
    void setRandomActivitiesEnabled(bool en) { m_randomActivitiesEnabled = en; }

    bool isAutomaticWalkingEnabled() const { return m_automaticWalkingEnabled; }
    void setAutomaticWalkingEnabled(bool en) { m_automaticWalkingEnabled = en; }

    bool isAutomaticJumpingEnabled() const { return m_automaticJumpingEnabled; }
    void setAutomaticJumpingEnabled(bool en) { m_automaticJumpingEnabled = en; }

    bool isParachuteJumpEnabled() const { return m_parachuteJumpEnabled; }
    void setParachuteJumpEnabled(bool en) { m_parachuteJumpEnabled = en; }

    bool isIdleAnimationsEnabled() const { return m_idleAnimationsEnabled; }
    void setIdleAnimationsEnabled(bool en) { m_idleAnimationsEnabled = en; }

    bool isDesktopRoamingEnabled() const { return m_desktopRoamingEnabled; }
    void setDesktopRoamingEnabled(bool en) { m_desktopRoamingEnabled = en; }

    bool isNightCalmMode() const { return m_nightCalmMode; }
    void setNightCalmMode(bool calm) { m_nightCalmMode = calm; }

    uint32_t randomU32();
    uint32_t randomRange(uint32_t minVal, uint32_t maxVal);

    float m_targetX;
    float m_targetY;
    float m_windowLeft;
    float m_windowRight;
    float m_windowTop;
    float m_windowBottom;
    float m_windowOffsetX;
    int m_roamCooldown;

private:
    DesktopBounds m_bounds;
    uint64_t m_rngState;

    float m_speedMultiplier;
    float m_roamFrequency;
    float m_jumpFrequency;
    float m_idleDurationMultiplier = 1.0f;

    bool m_autonomousEnabled = true;
    bool m_randomActivitiesEnabled = true;
    bool m_automaticWalkingEnabled = true;
    bool m_automaticJumpingEnabled = true;
    bool m_parachuteJumpEnabled = true;
    bool m_idleAnimationsEnabled = true;
    bool m_desktopRoamingEnabled = true;
    bool m_nightCalmMode = false;

    float m_x;
    float m_y;
    float m_vx;
    float m_vy;
    float m_scale;

    AnimState m_state;
    FacingDirection m_dir;
    PetMode m_mode;
    MovementMode m_movementMode;

    int m_stateTimer;
    int m_cursorTrackingTimer = 0;
    int m_cursorIdleTicks = 0;
    float m_trailTargetX = 0.0f;
    float m_trailTargetY = 0.0f;
    bool m_isGrounded;
    bool m_isDragged;
    HWND m_sittingWindow;
    HWND m_climbTargetHwnd;
    int m_perchedTime;
    bool m_isHovered;
    int m_hoverTimer;
    int m_landingTimer;
    int m_jumpPrepTimer;

    // Parachute Jump state
    ParachutePhase m_parachutePhase;
    int m_parachuteTimer;
    bool m_parachuteTargetFloor = false;
    PetMode m_prevMode;
    MovementMode m_prevMovementMode;

    void decideNextAction(uint64_t tick);
};

} // namespace cato

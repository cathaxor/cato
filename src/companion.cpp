#include "companion.h"
#include "window_tracker.h"
#include "log.h"
#include <algorithm>
#include <cmath>
#include <sstream>

namespace cato {

static inline float safeClamp(float v, float lo, float hi) {
    return (lo <= hi) ? std::clamp(v, lo, hi) : lo;
}

Companion::Companion(DesktopBounds bounds, float scale, PetMode mode, MovementMode movMode)
    : m_targetX(0), m_targetY(0), m_windowLeft(0), m_windowRight(0), m_windowTop(0), m_windowBottom(0),
      m_windowOffsetX(0), m_roamCooldown(0),
      m_bounds(bounds), m_rngState(0),
      m_speedMultiplier(1.0f), m_roamFrequency(1.0f), m_jumpFrequency(1.0f),
      m_x(bounds.left + 200.0f), m_y(bounds.bottom - BASE_HEIGHT * scale),
      m_vx(0.0f), m_vy(0.0f), m_scale(scale),
      m_state(AnimState::Idle), m_dir(FacingDirection::Right),
      m_mode(mode), m_movementMode(movMode),
      m_stateTimer(120), m_isGrounded(true), m_isDragged(false),
      m_sittingWindow(NULL), m_climbTargetHwnd(NULL),
      m_perchedTime(0), m_isHovered(false), m_hoverTimer(0), m_landingTimer(0), m_jumpPrepTimer(0),
      m_parachutePhase(ParachutePhase::None), m_parachuteTimer(0), m_parachuteTargetFloor(false),
      m_prevMode(mode), m_prevMovementMode(movMode) {
}

uint32_t Companion::randomU32() {
    if (m_rngState == 0) {
        m_rngState = (uint64_t)GetTickCount64() ^ 0x517cc1b727220a95ULL;
    }
    m_rngState ^= (m_rngState << 13);
    m_rngState ^= (m_rngState >> 7);
    m_rngState ^= (m_rngState << 17);
    return (uint32_t)(m_rngState & 0xFFFFFFFF);
}

uint32_t Companion::randomRange(uint32_t minVal, uint32_t maxVal) {
    if (minVal >= maxVal) return minVal;
    return minVal + (randomU32() % (maxVal - minVal + 1));
}

void Companion::setMode(PetMode mode) {
    m_mode = mode;
    if (m_mode == PetMode::Sleeping) {
        m_state = AnimState::Sleep;
        m_vx = 0.0f;
        m_stateTimer = 300;
    } else if (m_state == AnimState::Sleep) {
        m_state = (m_sittingWindow != NULL) ? AnimState::Perched : AnimState::Wake;
        m_stateTimer = 30;
    } else {
        // Responsively update state timer so personality change takes effect immediately!
        m_stateTimer = std::min(m_stateTimer, 10);
    }
}

void Companion::setMovementMode(MovementMode mode) {
    m_movementMode = mode;
    if (m_movementMode == MovementMode::DesktopOnly && (isPerchedOnWindow() || isClimbingOrApproaching())) {
        leaveWindow();
    }
}

void Companion::setScale(float scale) {
    m_scale = std::clamp(scale, 0.5f, 6.0f);
    if (m_isGrounded && !isPerchedOnWindow()) {
        m_y = getDesktopFloorAt(m_x, BASE_HEIGHT * m_scale, m_y);
    }
}

void Companion::jump() {
    if (m_isDragged || m_state == AnimState::ParachuteJump) return;
    if (isPerchedOnWindow()) {
        m_sittingWindow = NULL;
        m_climbTargetHwnd = NULL;
        m_isGrounded = true;
    }
    if (m_isGrounded) {
        m_cursorTrackingTimer = 0;
        m_state = AnimState::Jump;
        m_jumpPrepTimer = 8;
        m_stateTimer = 50;
        m_vx *= 0.5f;
    }
}

void Companion::run() {
    if (m_isDragged || m_state == AnimState::ParachuteJump) return;
    if (isPerchedOnWindow()) {
        m_sittingWindow = NULL;
        m_climbTargetHwnd = NULL;
        m_isGrounded = true;
    }
    if (m_isGrounded) {
        m_cursorTrackingTimer = 0;
        float catW = BASE_WIDTH * m_scale;
        float minX = m_bounds.left;
        float maxX = std::max(minX, m_bounds.right - catW);
        if (m_x < minX + 120.0f) {
            m_dir = FacingDirection::Right;
        } else if (m_x > maxX - 120.0f) {
            m_dir = FacingDirection::Left;
        }
        m_state = AnimState::Run;
        m_vx = ((m_dir == FacingDirection::Left) ? -4.0f : 4.0f) * m_speedMultiplier;
        m_stateTimer = 64;
    }
}

void Companion::walkLeft() {
    if (m_isDragged || m_state == AnimState::ParachuteJump) return;
    if (isPerchedOnWindow()) {
        m_sittingWindow = NULL;
        m_climbTargetHwnd = NULL;
        m_isGrounded = true;
    }
    if (m_isGrounded) {
        m_cursorTrackingTimer = 0;
        m_dir = FacingDirection::Left;
        m_vx = -1.5f * m_speedMultiplier;
        m_state = AnimState::Walk;
        m_stateTimer = 84;
    }
}

void Companion::walkRight() {
    if (m_isDragged || m_state == AnimState::ParachuteJump) return;
    if (isPerchedOnWindow()) {
        m_sittingWindow = NULL;
        m_climbTargetHwnd = NULL;
        m_isGrounded = true;
    }
    if (m_isGrounded) {
        m_cursorTrackingTimer = 0;
        m_dir = FacingDirection::Right;
        m_vx = 1.5f * m_speedMultiplier;
        m_state = AnimState::Walk;
        m_stateTimer = 84;
    }
}

void Companion::scratch() {
    if (m_isDragged || m_state == AnimState::ParachuteJump) return;
    m_cursorTrackingTimer = 0;
    m_state = AnimState::Scratch;
    m_vx = 0.0f;
    m_stateTimer = 100;
}

void Companion::groom() {
    if (m_isDragged || m_state == AnimState::ParachuteJump) return;
    m_cursorTrackingTimer = 0;
    m_state = AnimState::Groom;
    m_vx = 0.0f;
    m_stateTimer = 120;
}

void Companion::play() {
    if (m_isDragged || m_state == AnimState::ParachuteJump) return;
    m_cursorTrackingTimer = 0;
    m_state = AnimState::Play;
    m_vx = 0.0f;
    m_stateTimer = 90;
}

void Companion::sleep() {
    if (m_isDragged || m_state == AnimState::ParachuteJump) return;
    m_state = AnimState::Sleep;
    m_vx = 0.0f;
    m_stateTimer = 300;
}

void Companion::idle() {
    if (m_isDragged || m_state == AnimState::ParachuteJump) return;
    m_vx = 0.0f;
    m_state = (m_sittingWindow != NULL) ? AnimState::Perched : AnimState::Idle;
    m_stateTimer = (int)std::round(120 * m_idleDurationMultiplier);
}

void Companion::pet() {
    // Never interrupt aerial, climbing, dragging, or sleeping states
    if (m_isDragged || !m_isGrounded ||
        m_state == AnimState::Sleep ||
        m_state == AnimState::ParachuteJump ||
        m_state == AnimState::Climbing ||
        m_state == AnimState::ApproachingWindow ||
        m_state == AnimState::Jump ||
        m_state == AnimState::Falling ||
        m_state == AnimState::ReturnToDesktop) {
        return;
    }
    m_state = AnimState::Petting;
    m_vx = 0.0f;
    m_hoverTimer = 60;
}

void Companion::startHover() {
    m_isHovered = true;
    pet();
}

void Companion::endHover() {
    m_isHovered = false;
}

void Companion::startParachuteJump(bool force) {
    if ((!force && !m_parachuteJumpEnabled) || m_isDragged || m_state == AnimState::ParachuteJump) return;

    m_prevMode = m_mode;
    m_prevMovementMode = m_movementMode;
    m_state = AnimState::ParachuteJump;
    m_parachutePhase = ParachutePhase::CrouchPrep;
    m_parachuteTimer = 0;
    m_parachuteTargetFloor = false;
    m_vx = 0.0f;
    m_vy = 0.0f;
    m_isGrounded = false;
    m_sittingWindow = NULL;
    m_climbTargetHwnd = NULL;
    Logger::logInfo("[Companion] Parachute Jump triggered!");
}

DesktopBounds Companion::queryDesktopBounds(POINT catPt) {
    DesktopBounds db;
    db.virtualLeft = (float)GetSystemMetrics(SM_XVIRTUALSCREEN);
    db.virtualTop = (float)GetSystemMetrics(SM_YVIRTUALSCREEN);
    db.virtualRight = db.virtualLeft + (float)GetSystemMetrics(SM_CXVIRTUALSCREEN);
    db.virtualBottom = db.virtualTop + (float)GetSystemMetrics(SM_CYVIRTUALSCREEN);
    db.isMultiMonitor = (GetSystemMetrics(SM_CMONITORS) > 1);

    HMONITOR hMon = MonitorFromPoint(catPt, MONITOR_DEFAULTTONEAREST);
    if (hMon) {
        MONITORINFO mi = { sizeof(MONITORINFO) };
        if (GetMonitorInfoW(hMon, &mi)) {
            db.left = (float)mi.rcWork.left;
            db.top = (float)mi.rcWork.top;
            db.right = (float)mi.rcWork.right;
            db.bottom = (float)mi.rcWork.bottom;
            return db;
        }
    }

    RECT rc = {0};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &rc, 0);
    db.left = (float)rc.left;
    db.top = (float)rc.top;
    db.right = (float)(rc.right > 0 ? rc.right : GetSystemMetrics(SM_CXSCREEN));
    db.bottom = (float)(rc.bottom > 0 ? rc.bottom : GetSystemMetrics(SM_CYSCREEN));
    return db;
}

float Companion::getDesktopFloorAt(float x, float catH, float refY) {
    POINT pt = { (int)x, (int)refY };
    HMONITOR hMon = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
    if (hMon) {
        MONITORINFO mi = { sizeof(MONITORINFO) };
        if (GetMonitorInfoW(hMon, &mi)) {
            return (float)mi.rcWork.bottom - catH;
        }
    }
    return (float)GetSystemMetrics(SM_CYSCREEN) - catH - 40.0f;
}

void Companion::followTarget(float targetX, float targetY, bool isRunning, float stopDistance, float speedMult, bool isInstant, float cursorVx, float cursorVy) {
    if (m_isDragged || isClimbingOrApproaching() || isParachuting()) {
        return;
    }

    bool isFreshTracking = (m_cursorTrackingTimer <= 0);
    m_cursorTrackingTimer = 25; // Keep 2D cursor tracking alive

    // Wake up temporarily from sleep or passive activities without permanently mutating user PetMode
    if (m_state == AnimState::Sleep || m_state == AnimState::Scratch || m_state == AnimState::Groom || m_state == AnimState::Wake) {
        m_state = AnimState::Idle;
        m_stateTimer = 0;
        m_cursorIdleTicks = 0;
    }

    float catW = BASE_WIDTH * m_scale;
    float catH = BASE_HEIGHT * m_scale;
    float catCenterX = m_x + catW * 0.5f;
    float catCenterY = m_y + catH * 0.5f;

    // Multi-monitor screen bounds
    float minX = m_bounds.virtualLeft;
    float maxX = std::max(minX, m_bounds.virtualRight - catW);
    float minY = m_bounds.virtualTop;
    float desktopFloor = std::max(minY, getDesktopFloorAt(m_x + catW * 0.5f, catH, m_y + catH * 0.5f));

    // If perched on a window ledge and cursor moved away, hop off smoothly to follow cursor
    if (isPerchedOnWindow()) {
        float ledgeDistX = std::abs(targetX - catCenterX);
        float ledgeDistY = std::abs(targetY - catCenterY);
        if (ledgeDistX > 90.0f || ledgeDistY > 70.0f || isInstant) {
            leaveWindow();
        }
    }

    // Trailing behind cursor motion ("picone picone asbe"):
    float curCursorSpeed = std::hypot(cursorVx, cursorVy);
    float destX = 0.0f;
    float destY = 0.0f;

    if (curCursorSpeed > 1.2f) {
        // Cursor is moving: cat follows smoothly in the wake behind the cursor motion vector
        float normVx = cursorVx / curCursorSpeed;
        float normVy = cursorVy / curCursorSpeed;
        float trailDist = isInstant ? 36.0f : (isRunning ? 54.0f : 72.0f);

        float desiredTrailX = targetX - normVx * trailDist;
        float desiredTrailY = targetY - normVy * trailDist;

        destX = desiredTrailX - catW * 0.5f;
        destY = desiredTrailY - catH * 0.5f;
    } else {
        // Cursor is stationary or moving slowly: settle right beside or slightly behind the resting point
        float sideOffset = (catCenterX < targetX) ? (-catW * 0.75f) : (catW * 0.25f);
        destX = targetX + sideOffset;
        destY = targetY - catH * 0.35f;
    }

    // Smooth trailing target filter for natural curved steering
    if (isFreshTracking || (m_trailTargetX == 0.0f && m_trailTargetY == 0.0f)) {
        m_trailTargetX = destX;
        m_trailTargetY = destY;
    } else {
        float easeRate = isInstant ? 0.42f : 0.28f;
        m_trailTargetX += (destX - m_trailTargetX) * easeRate;
        m_trailTargetY += (destY - m_trailTargetY) * easeRate;
    }

    m_trailTargetX = safeClamp(m_trailTargetX, minX, maxX);
    m_trailTargetY = safeClamp(m_trailTargetY, minY, desktopFloor);

    float dx = m_trailTargetX - m_x;
    float dy = m_trailTargetY - m_y;
    float dist = std::hypot(dx, dy);

    // Dynamic arrival distance
    float arriveDist = isInstant ? 10.0f : (isRunning ? 16.0f : (stopDistance > 10.0f ? stopDistance : 22.0f));

    if (dist <= arriveDist || (dist <= 26.0f && curCursorSpeed < 0.8f)) {
        // Reached destination / cursor resting spot: smoothly dampen velocity
        m_vx *= 0.65f;
        m_vy *= 0.65f;
        if (std::abs(m_vx) < 0.1f) m_vx = 0.0f;
        if (std::abs(m_vy) < 0.1f) m_vy = 0.0f;

        m_cursorIdleTicks++;

        if (isRunning && dist <= 24.0f) {
            // Playful chase: swats and bats at cursor playfully!
            m_state = AnimState::Play;
            m_stateTimer = 35;
        } else if (m_cursorIdleTicks > 75) {
            // After standing attentive for ~1.2s, gracefully sits down!
            m_state = AnimState::Sit;
            m_stateTimer = 60;
        } else {
            m_state = AnimState::Idle;
            m_stateTimer = 30;
        }

        m_dir = (targetX > catCenterX) ? FacingDirection::Right : FacingDirection::Left;
    } else {
        // In motion towards trailing target:
        m_cursorIdleTicks = 0;

        float baseSpeed = 0.0f;
        // Dynamic gait switching: always maintain a smooth 90px walking zone beyond arriveDist
        float runThreshold = std::max(95.0f, arriveDist + 90.0f);
        if (dist > runThreshold || curCursorSpeed >= 8.0f) {
            // Sprinting / Running to catch up!
            m_state = AnimState::Run;
            m_stateTimer = 25;

            float distFactor = 5.2f + (dist * 0.065f);
            if (isInstant) {
                baseSpeed = std::clamp(distFactor + (curCursorSpeed * 0.25f), 5.5f, 26.0f);
            } else if (isRunning) {
                baseSpeed = std::clamp(distFactor + (curCursorSpeed * 0.20f), 5.0f, 18.0f);
            } else {
                baseSpeed = std::clamp(distFactor, 4.5f, 12.0f);
            }
        } else {
            // Walking softly and slowly behind the cursor ("aste aste haita")
            m_state = AnimState::Walk;
            m_stateTimer = 25;

            float denom = std::max(1.0f, runThreshold - arriveDist);
            float t = (dist - arriveDist) / denom;
            t = std::clamp(t, 0.0f, 1.0f);
            baseSpeed = 1.8f + t * 2.6f; // Eases softly from 1.8 px/frame to 4.4 px/frame
        }

        float normX = dx / dist;
        float normY = dy / dist;

        float targetSpeed = baseSpeed * m_speedMultiplier * speedMult;
        float desiredVx = normX * targetSpeed;
        float desiredVy = normY * targetSpeed;

        // Steering acceleration for lifelike feline curves and inertia
        float curSpeed = std::hypot(m_vx, m_vy);
        float accelRate = (targetSpeed > curSpeed) ? 0.18f : 0.26f;
        m_vx += (desiredVx - m_vx) * accelRate;
        m_vy += (desiredVy - m_vy) * accelRate;

        m_x += m_vx;
        m_y += m_vy;

        // Direction facing with deadband to prevent flickering
        if (m_vx > 0.35f) {
            m_dir = FacingDirection::Right;
        } else if (m_vx < -0.35f) {
            m_dir = FacingDirection::Left;
        }

        m_isGrounded = (m_y >= desktopFloor - 4.0f);
    }

    // Boundary protection: Cato NEVER leaves desktop bounds
    m_x = safeClamp(m_x, minX, maxX);
    m_y = safeClamp(m_y, minY, desktopFloor);
}

void Companion::approachWindow(
    HWND hwnd,
    float targetX,
    float targetY,
    float winLeft,
    float winRight,
    float winTop,
    float winBottom
) {
    if (!hwnd || !IsWindow(hwnd)) return;

    // 1. If already perched on this exact window, update ledge positions smoothly
    if (m_sittingWindow == hwnd) {
        m_targetX = targetX;
        m_targetY = targetY;
        m_windowLeft = winLeft;
        m_windowRight = winRight;
        m_windowTop = winTop;
        m_windowBottom = winBottom;
        if (m_state == AnimState::Perched || m_state == AnimState::Sit ||
            m_state == AnimState::Groom || m_state == AnimState::Scratch ||
            m_state == AnimState::Sleep || m_state == AnimState::Land) {
            m_x = targetX;
            m_y = targetY;
        }
        return;
    }

    // 2. If already in middle of climbing to this window, just update coordinates
    if (m_climbTargetHwnd == hwnd && (m_state == AnimState::ApproachingWindow || m_state == AnimState::Climbing || m_state == AnimState::Land)) {
        m_targetX = targetX;
        m_targetY = targetY;
        m_windowLeft = winLeft;
        m_windowRight = winRight;
        m_windowTop = winTop;
        m_windowBottom = winBottom;
        return;
    }

    // 3. If currently climbing or perched on a DIFFERENT window, don't interrupt!
    if (m_climbTargetHwnd != NULL && m_climbTargetHwnd != hwnd && (m_state == AnimState::ApproachingWindow || m_state == AnimState::Climbing)) {
        return;
    }
    if (m_sittingWindow != NULL && m_sittingWindow != hwnd) {
        leaveWindow();
        return;
    }

    // 4. Initiate new approach
    m_climbTargetHwnd = hwnd;
    m_sittingWindow = NULL;
    m_targetX = targetX;
    m_targetY = targetY;
    m_windowLeft = winLeft;
    m_windowRight = winRight;
    m_windowTop = winTop;
    m_windowBottom = winBottom;

    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    std::wstring pName = WindowTracker::getProcessName(pid);
    std::string sName;
    if (!pName.empty()) {
        int u8Len = WideCharToMultiByte(CP_UTF8, 0, pName.c_str(), (int)pName.size(), NULL, 0, NULL, NULL);
        if (u8Len > 0) {
            sName.resize(u8Len);
            WideCharToMultiByte(CP_UTF8, 0, pName.c_str(), (int)pName.size(), sName.data(), u8Len, NULL, NULL);
        }
    }
    std::ostringstream ss;
    ss << "[WindowTracker] Active window acquired: HWND 0x" << std::hex << (uintptr_t)hwnd
       << std::dec << " [" << sName << "] target: (" << (int)targetX << ", " << (int)targetY << ")";
    Logger::logInfo(ss.str());

    m_state = AnimState::ApproachingWindow;
    float approachEdge = (m_x < (winLeft + winRight) / 2.0f) ? winLeft : winRight;
    m_dir = (approachEdge > m_x) ? FacingDirection::Right : FacingDirection::Left;
}

void Companion::updatePerchedWindowBounds(
    HWND hwnd,
    float targetX,
    float targetY,
    float winLeft,
    float winRight,
    float winTop,
    float winBottom
) {
    if (m_sittingWindow == hwnd) {
        m_targetX = targetX;
        m_targetY = targetY;
        m_windowLeft = winLeft;
        m_windowRight = winRight;
        m_windowTop = winTop;
        m_windowBottom = winBottom;
        if (m_state == AnimState::Perched || m_state == AnimState::Sit ||
            m_state == AnimState::Groom || m_state == AnimState::Scratch ||
            m_state == AnimState::Sleep || m_state == AnimState::Land) {
            m_x = targetX;
            m_y = targetY;
        }
    }
}

void Companion::leaveWindow() {
    m_sittingWindow = NULL;
    m_climbTargetHwnd = NULL;
    m_isGrounded = false;
    m_state = AnimState::ReturnToDesktop;
    m_vy = 1.5f;
    m_vx = ((m_dir == FacingDirection::Left) ? -1.0f : 1.0f) * m_speedMultiplier;
    m_perchedTime = 0;
    m_roamCooldown = 600; // 10 seconds of desktop roaming before seeking windows again
}

void Companion::parachuteFromClosedWindow() {
    if (!m_parachuteJumpEnabled) {
        leaveWindow();
        return;
    }

    float catH = BASE_HEIGHT * m_scale;
    float desktopFloor = getDesktopFloorAt(m_x, catH, m_y + catH * 0.5f);

    // If already grounded or near desktop floor (within 35px), settle directly into sitting on desktop
    if (m_isGrounded || m_y >= desktopFloor - 35.0f) {
        m_sittingWindow = NULL;
        m_climbTargetHwnd = NULL;
        m_y = desktopFloor;
        m_vy = 0.0f;
        m_vx = 0.0f;
        m_isGrounded = true;
        m_state = AnimState::Sit;
        m_stateTimer = 180;
        m_roamCooldown = 400;
        return;
    }

    m_prevMode = m_mode;
    m_prevMovementMode = m_movementMode;
    m_sittingWindow = NULL;
    m_climbTargetHwnd = NULL;
    m_isGrounded = false;
    m_state = AnimState::ParachuteJump;
    m_parachutePhase = ParachutePhase::Deploying; // Blossom open immediately in mid-air
    m_parachuteTimer = 0;
    m_parachuteTargetFloor = true; // Specifically targets desktop floor ("niche desktop e bosbe")
    m_vx = 0.0f;
    m_vy = 0.6f;
    m_perchedTime = 0;
    m_roamCooldown = 400; // Peaceful desktop roaming before seeking windows again

    Logger::logInfo("[Companion] App closed or minimized! Parachute deployed for safe descent to desktop floor.");
}

void Companion::update(uint64_t tick, const DesktopBounds& bounds) {
    m_bounds = bounds;
    float catW = BASE_WIDTH * m_scale;
    float catH = BASE_HEIGHT * m_scale;

    bool canTraverseMonitors = bounds.isMultiMonitor || (m_movementMode == MovementMode::RoamEverywhere);
    float minX = canTraverseMonitors ? bounds.virtualLeft : bounds.left;
    float maxX = canTraverseMonitors ? std::max(bounds.virtualLeft, bounds.virtualRight - catW) : std::max(bounds.left, bounds.right - catW);
    float minY = canTraverseMonitors ? bounds.virtualTop : bounds.top;
    float desktopFloor = std::max(minY, getDesktopFloorAt(m_x + catW * 0.5f, catH, m_y + catH * 0.5f));

    // Decrement roam cooldown if active
    if (m_roamCooldown > 0) {
        m_roamCooldown--;
    }

    // 1. Mouse drag state
    if (m_isDragged) {
        m_state = AnimState::Dragged;
        m_parachutePhase = ParachutePhase::None;
        m_vx = 0.0f;
        m_vy = 0.0f;
        m_sittingWindow = NULL;
        m_climbTargetHwnd = NULL;
        m_x = safeClamp(m_x, minX, maxX);
        m_y = safeClamp(m_y, minY, desktopFloor);
        return;
    }

    // 1b. Parachute Jump sequence handling
    if (m_state == AnimState::ParachuteJump) {
        switch (m_parachutePhase) {
            case ParachutePhase::CrouchPrep: {
                m_parachuteTimer++;
                m_vx = 0.0f;
                m_vy = 0.0f;
                if (m_parachuteTimer >= 18) {
                    m_parachutePhase = ParachutePhase::LeapUpward;
                    m_parachuteTimer = 0;
                    m_vy = -13.5f;
                    m_isGrounded = false;
                }
                break;
            }
            case ParachutePhase::LeapUpward: {
                m_vy += 0.45f;
                m_y += m_vy;
                if (m_y <= minY + 20.0f) {
                    m_y = minY + 20.0f;
                    m_vy = 0.0f;
                }
                if (m_vy >= -1.0f) {
                    m_parachutePhase = ParachutePhase::Deploying;
                    m_parachuteTimer = 0;
                    m_vy = 0.5f;
                }
                break;
            }
            case ParachutePhase::Deploying: {
                m_parachuteTimer++;
                m_y += 0.6f;
                if (m_parachuteTimer >= 14) {
                    m_parachutePhase = ParachutePhase::Gliding;
                    m_parachuteTimer = 0;
                }
                break;
            }
            case ParachutePhase::Gliding: {
                m_parachuteTimer++;
                // Gentle floating descent
                m_vy = 1.35f;
                m_y += m_vy;

                // Organic horizontal sway
                float sway = std::sin(m_parachuteTimer * 0.06f) * 1.6f;
                m_x += sway;
                m_dir = (sway >= 0) ? FacingDirection::Right : FacingDirection::Left;

                // Check landing on active application window ledge (ignored if descending to desktop floor)
                bool landedOnWindow = false;
                WindowLedge ledge;
                if (!m_parachuteTargetFloor && m_movementMode != MovementMode::DesktopOnly && WindowTracker::getActiveWindowLedge({}, ledge)) {
                    float overlap = 4.0f * m_scale;
                    float ledgeY = (float)ledge.rect.top - catH + overlap;
                    if (m_y >= ledgeY - 2.0f && m_y <= ledgeY + 12.0f &&
                        (m_x + catW * 0.5f) >= (float)ledge.rect.left &&
                        (m_x + catW * 0.5f) <= (float)ledge.rect.right) {
                        m_y = ledgeY;
                        m_sittingWindow = ledge.hwnd;
                        m_targetX = m_x;
                        m_targetY = ledgeY;
                        m_windowLeft = (float)ledge.rect.left;
                        m_windowRight = (float)ledge.rect.right;
                        m_windowTop = (float)ledge.rect.top;
                        m_windowBottom = (float)ledge.rect.bottom;
                        landedOnWindow = true;
                    }
                }

                // Check landing on desktop floor
                if (landedOnWindow || m_y >= desktopFloor) {
                    if (!landedOnWindow) {
                        m_y = desktopFloor;
                        m_sittingWindow = NULL;
                    }
                    m_vy = 0.0f;
                    m_vx = 0.0f;
                    m_isGrounded = true;
                    m_parachutePhase = ParachutePhase::Landing;
                    m_parachuteTimer = 0;
                    Logger::logInfo("[Companion] Parachute safely landed!");
                }
                break;
            }
            case ParachutePhase::Landing: {
                m_parachuteTimer++;
                m_vx = 0.0f;
                m_vy = 0.0f;
                if (m_parachuteTimer >= 18) {
                    // Completed! Return to previous mode
                    m_mode = m_prevMode;
                    m_movementMode = m_prevMovementMode;
                    if (m_parachuteTargetFloor || m_sittingWindow == NULL) {
                        m_state = AnimState::Sit; // "niche desktop e bosbe"
                        m_stateTimer = 180; // Sits peacefully on desktop floor for ~3s
                        m_sittingWindow = NULL;
                    } else {
                        m_state = AnimState::Perched;
                        m_stateTimer = 100;
                    }
                    m_parachutePhase = ParachutePhase::None;
                    m_parachuteTargetFloor = false;
                    m_perchedTime = 0;
                }
                break;
            }
            default:
                break;
        }

        m_x = safeClamp(m_x, minX, maxX);
        m_y = safeClamp(m_y, minY, desktopFloor);
        return;
    }

    // 1c. Jump preparation crouch
    if (m_state == AnimState::Jump && m_isGrounded) {
        m_vx = 0.0f;
        if (m_jumpPrepTimer > 0) {
            m_jumpPrepTimer--;
            return;
        } else {
            m_vy = -8.0f;
            m_isGrounded = false;
        }
    }

    // 2. Waking stretch transition
    if (m_state == AnimState::Wake) {
        if (m_stateTimer > 0) {
            m_stateTimer--;
            return;
        } else {
            m_state = (m_sittingWindow != NULL) ? AnimState::Perched : AnimState::Idle;
            m_stateTimer = 80;
        }
    }

    // 3. Landing cushion transition
    if (m_state == AnimState::Land) {
        m_vx = 0.0f;
        if (m_landingTimer > 0) {
            m_landingTimer--;
            return;
        } else {
            m_state = (m_sittingWindow != NULL) ? AnimState::Perched : AnimState::Idle;
            m_stateTimer = 140;
            m_perchedTime = 0;
            m_isGrounded = true;
        }
    }

    // 4. Petting hover reaction
    if (m_state == AnimState::Petting) {
        if (m_isHovered) {
            m_hoverTimer = 40;
            return;
        } else if (m_hoverTimer > 0) {
            m_hoverTimer--;
            return;
        } else {
            m_state = (m_sittingWindow != NULL) ? AnimState::Perched : AnimState::Idle;
            m_stateTimer = 60;
        }
    }

    // 5. Approaching window base on desktop floor
    if (m_state == AnimState::ApproachingWindow) {
        if (!m_climbTargetHwnd || !IsWindow(m_climbTargetHwnd) || IsIconic(m_climbTargetHwnd)) {
            leaveWindow();
            return;
        }

        // Live track the target window bounds
        RECT wr;
        if (WindowTracker::getWindowBounds(m_climbTargetHwnd, wr)) {
            m_windowLeft = (float)wr.left;
            m_windowRight = (float)wr.right;
            m_windowTop = (float)wr.top;
            m_windowBottom = (float)wr.bottom;
            float overlap = 4.0f * m_scale;
            m_targetY = std::max(minY, (float)wr.top - catH + overlap);
            m_targetX = safeClamp((m_windowLeft + m_windowRight) / 2.0f, m_windowLeft + 20.0f, m_windowRight - catW - 20.0f);
        }

        float approachEdge = (m_x < (m_windowLeft + m_windowRight) / 2.0f) ? m_windowLeft : (m_windowRight - catW);
        approachEdge = safeClamp(approachEdge, minX, maxX);
        float dx = approachEdge - m_x;
        float step = 5.6f * m_speedMultiplier * (m_nightCalmMode ? 0.75f : 1.0f);

        if (std::abs(dx) > std::max(1.0f, step)) {
            m_dir = (dx > 0) ? FacingDirection::Right : FacingDirection::Left;
            m_vx = step * ((dx > 0) ? 1.0f : -1.0f);
            m_x += m_vx;
            m_y = desktopFloor;
        } else {
            // Arrived at window edge! Start climbing vertically
            m_x = approachEdge;
            m_vx = 0.0f;
            m_state = AnimState::Climbing;
            m_dir = (approachEdge == m_windowLeft) ? FacingDirection::Right : FacingDirection::Left;
        }
        return;
    }

    // 6. Climbing vertically along window side border
    if (m_state == AnimState::Climbing) {
        if (!m_climbTargetHwnd || !IsWindow(m_climbTargetHwnd) || IsIconic(m_climbTargetHwnd)) {
            parachuteFromClosedWindow();
            return;
        }

        // Live track the target window bounds while climbing
        RECT wr;
        if (WindowTracker::getWindowBounds(m_climbTargetHwnd, wr)) {
            m_windowLeft = (float)wr.left;
            m_windowRight = (float)wr.right;
            m_windowTop = (float)wr.top;
            m_windowBottom = (float)wr.bottom;
            float overlap = 4.0f * m_scale;
            m_targetY = std::max(minY, (float)wr.top - catH + overlap);
            m_targetX = safeClamp((m_windowLeft + m_windowRight) / 2.0f, m_windowLeft + 20.0f, m_windowRight - catW - 20.0f);
        }

        float dy = m_targetY - m_y;
        float climbStep = 6.8f * m_speedMultiplier * (m_nightCalmMode ? 0.8f : 1.0f);
        if (std::abs(dy) > std::max(1.0f, climbStep)) {
            // Agile climb without overshoot oscillation at any speed multiplier
            m_vy = climbStep * ((dy > 0.0f) ? 1.0f : -1.0f);
            m_y += m_vy;
            if (dy < 0.0f) m_isGrounded = false;
        } else {
            // Reached top ledge! Transition onto upper border smoothly (ZERO TELEPORTATION)
            m_y = m_targetY;
            m_vy = 0.0f;
            m_vx = 0.0f;
            m_sittingWindow = m_climbTargetHwnd;
            m_climbTargetHwnd = NULL;
            m_isGrounded = true;
            m_perchedTime = 0;

            float dx = m_targetX - m_x;
            float walkStep = 3.0f * m_speedMultiplier;
            if (std::abs(dx) > std::max(6.0f, walkStep)) {
                m_state = AnimState::Walk;
                m_dir = (dx > 0) ? FacingDirection::Right : FacingDirection::Left;
                m_vx = ((dx > 0) ? 3.0f : -3.0f) * m_speedMultiplier;
                m_stateTimer = 120;
            } else {
                m_x = m_targetX;
                m_state = AnimState::Land;
                m_landingTimer = 14;
            }
        }
        return;
    }

    // 7. Walking along the top window ledge towards center
    if (m_sittingWindow != NULL && m_state == AnimState::Walk) {
        if (!IsWindow(m_sittingWindow) || IsIconic(m_sittingWindow)) {
            parachuteFromClosedWindow();
            return;
        }

        m_y = m_targetY;
        float dx = m_targetX - m_x;
        float ledgeStep = 3.0f * m_speedMultiplier * (m_nightCalmMode ? 0.75f : 1.0f);
        if (std::abs(dx) > std::max(1.0f, ledgeStep)) {
            m_dir = (dx > 0) ? FacingDirection::Right : FacingDirection::Left;
            m_vx = ((dx > 0) ? ledgeStep : -ledgeStep);
            m_x += m_vx;
        } else {
            m_x = m_targetX;
            m_vx = 0.0f;
            m_state = AnimState::Land;
            m_landingTimer = 14;
        }
        return;
    }

    // 8. Perched securely on window ledge
    if (isPerchedOnWindow()) {
        if (!m_sittingWindow || !IsWindow(m_sittingWindow) || IsIconic(m_sittingWindow)) {
            parachuteFromClosedWindow();
            return;
        }

        m_x = m_targetX;
        m_y = m_targetY;
        m_vx = 0.0f;
        m_vy = 0.0f;
        m_isGrounded = true;
        m_perchedTime++;

        // In RoamEverywhere mode, after sitting comfortably on a window for ~60 seconds (3600 ticks),
        // Cato naturally jumps down and explores the desktop!
        if (m_movementMode == MovementMode::RoamEverywhere && m_perchedTime > 3600) {
            leaveWindow();
            return;
        }

        if (m_stateTimer > 0) {
            m_stateTimer--;
        } else {
            decideNextAction(tick);
        }
        return;
    }

    // 9. Returning to desktop floor (smooth fall / jump down)
    if (m_state == AnimState::ReturnToDesktop || m_state == AnimState::Falling) {
        m_vy += 0.55f;
        m_y += m_vy;
        m_x += m_vx;

        if (m_y >= desktopFloor) {
            m_y = desktopFloor;
            m_vy = 0.0f;
            m_vx = 0.0f;
            m_isGrounded = true;
            m_state = AnimState::Land;
            m_landingTimer = 12;
        }
        m_x = safeClamp(m_x, minX, maxX);
        return;
    }

    // 10. Desktop movement and physics
    if (m_cursorTrackingTimer > 0) {
        m_cursorTrackingTimer--;
    }

    if (m_cursorTrackingTimer <= 0) {
        // Stationary states: zero velocity to eliminate foot sliding
        if (m_state == AnimState::Idle || m_state == AnimState::Sit ||
            m_state == AnimState::Perched || m_state == AnimState::Sleep ||
            m_state == AnimState::Wake || m_state == AnimState::Scratch ||
            m_state == AnimState::Groom || m_state == AnimState::Play ||
            m_state == AnimState::Petting || m_state == AnimState::Land) {
            m_vx = 0.0f;
        }

        m_x += m_vx;

        // Re-engage gravity if floor dropped (e.g. taskbar hid, taller monitor, or dismount from window)
        if (m_isGrounded && m_sittingWindow == NULL && m_y < desktopFloor - 1.5f) {
            m_isGrounded = false;
        }

        // Gravity applies when not tracking cursor
        if (!m_isGrounded) {
            m_vy += 0.45f;
            m_y += m_vy;

            if (m_vy > 1.5f && m_state != AnimState::Jump) {
                m_state = AnimState::Falling;
            }

            if (m_y >= desktopFloor) {
                m_y = desktopFloor;
                m_vy = 0.0f;
                m_vx = 0.0f;
                m_isGrounded = true;
                if (m_state == AnimState::Jump || m_state == AnimState::Falling) {
                    m_state = AnimState::Land;
                    m_landingTimer = 12;
                }
            }
        }

        // Boundary protection: Cato NEVER falls below desktop floor or leaves monitor!
        m_x = safeClamp(m_x, minX, maxX);
        m_y = safeClamp(m_y, minY, desktopFloor);

        // Wall bounce
        if (m_x <= minX) {
            m_x = minX;
            if (m_vx < 0.0f) {
                m_vx = -m_vx;
                m_dir = FacingDirection::Right;
            }
        } else if (m_x >= maxX) {
            m_x = maxX;
            if (m_vx > 0.0f) {
                m_vx = -m_vx;
                m_dir = FacingDirection::Left;
            }
        }

        if (m_stateTimer > 0) {
            m_stateTimer--;
        } else {
            decideNextAction(tick);
        }
    } else {
        // While actively tracking cursor in 2D, maintain boundaries & state timer
        m_x = safeClamp(m_x, minX, maxX);
        m_y = safeClamp(m_y, minY, desktopFloor);

        if (m_stateTimer > 0) {
            m_stateTimer--;
        }
    }
}

void Companion::decideNextAction(uint64_t tick) {
    (void)tick;
    if (m_cursorTrackingTimer > 0) {
        return; // Suppress autonomous actions while actively tracking cursor
    }
    if (!m_autonomousEnabled) {
        m_state = AnimState::Idle;
        m_vx = 0.0f;
        m_stateTimer = 180;
        return;
    }

    if (m_mode == PetMode::Sleeping) {
        m_state = AnimState::Sleep;
        m_vx = 0.0f;
        m_stateTimer = 300;
        return;
    }

    uint32_t roll = randomRange(0, 99);
    float catW = BASE_WIDTH * m_scale;
    bool canTraverseMonitors = m_bounds.isMultiMonitor || (m_movementMode == MovementMode::RoamEverywhere);
    float minX = canTraverseMonitors ? m_bounds.virtualLeft : m_bounds.left;
    float maxX = canTraverseMonitors ? std::max(minX, m_bounds.virtualRight - catW) : std::max(minX, m_bounds.right - catW);

    // If perched on window, cycle between perched poses (NEVER walk off ledge!)
    if (isPerchedOnWindow()) {
        // Natural dismount roll: only after generous perching duration (>= 50s) in Roam mode
        if (m_movementMode == MovementMode::RoamEverywhere && m_perchedTime > 3000 && (roll < 10)) {
            leaveWindow();
            return;
        }

        if (roll < 55) {
            m_state = AnimState::Perched;
            m_vx = 0.0f;
            m_stateTimer = (int)std::round(randomRange(120, 200) * m_idleDurationMultiplier);
        } else if (roll < 75) {
            if (m_randomActivitiesEnabled && m_idleAnimationsEnabled) groom();
            else { m_state = AnimState::Perched; m_stateTimer = (int)std::round(150 * m_idleDurationMultiplier); }
        } else if (roll < 90) {
            if (m_randomActivitiesEnabled && m_idleAnimationsEnabled) scratch();
            else { m_state = AnimState::Perched; m_stateTimer = (int)std::round(150 * m_idleDurationMultiplier); }
        } else {
            // Cozy nap on window ledge
            m_state = AnimState::Sleep;
            m_vx = 0.0f;
            m_stateTimer = (int)std::round(randomRange(140, 220) * m_idleDurationMultiplier);
        }
        return;
    }

    // Desktop behaviors
    if (m_mode == PetMode::Playful) {
        bool canWalk = m_automaticWalkingEnabled && m_desktopRoamingEnabled;
        uint32_t walkThresh = canWalk ? (uint32_t)std::clamp((int)std::round(35.0f * m_roamFrequency), 15, 60) : 0;
        uint32_t runThresh = canWalk ? (walkThresh + 20) : 0;
        uint32_t jumpThresh = m_automaticJumpingEnabled ? (runThresh + (uint32_t)std::clamp((int)std::round(18.0f * m_jumpFrequency), 6, 28)) : runThresh;
        uint32_t playThresh = m_randomActivitiesEnabled ? (jumpThresh + 14) : jumpThresh;
        uint32_t scratchThresh = (m_randomActivitiesEnabled && m_idleAnimationsEnabled) ? (playThresh + 8) : playThresh;

        if (roll < walkThresh) {
            m_state = AnimState::Walk;
            if (m_x < minX + 120.0f) {
                m_dir = FacingDirection::Right;
            } else if (m_x > maxX - 120.0f) {
                m_dir = FacingDirection::Left;
            } else {
                if (randomRange(0, 99) < 40) {
                    m_dir = (m_dir == FacingDirection::Left) ? FacingDirection::Right : FacingDirection::Left;
                }
            }
            m_vx = ((m_dir == FacingDirection::Left) ? -2.25f : 2.25f) * m_speedMultiplier;
            m_stateTimer = (int)randomRange(70, 130);
        } else if (roll < runThresh) {
            run();
        } else if (roll < jumpThresh) {
            jump();
        } else if (roll < playThresh) {
            if (m_randomActivitiesEnabled) play();
            else { m_state = AnimState::Idle; m_vx = 0.0f; m_stateTimer = (int)std::round(60 * m_idleDurationMultiplier); }
        } else if (roll < scratchThresh) {
            if (m_randomActivitiesEnabled && m_idleAnimationsEnabled) scratch();
            else { m_state = AnimState::Idle; m_vx = 0.0f; m_stateTimer = (int)std::round(60 * m_idleDurationMultiplier); }
        } else {
            m_state = AnimState::Idle;
            m_vx = 0.0f;
            m_stateTimer = (int)std::round(randomRange(40, 70) * m_idleDurationMultiplier);
        }
    } else if (m_mode == PetMode::Balanced) {
        // Balanced Mode: active, lively, autonomous cat companion!
        bool canWalk = m_automaticWalkingEnabled && m_desktopRoamingEnabled;
        uint32_t walkThresh = canWalk ? (uint32_t)std::clamp((int)std::round(45.0f * m_roamFrequency), 20, 75) : 0;
        float pauseFactor = 1.0f / std::clamp(m_roamFrequency, 0.4f, 2.5f);

        uint32_t jumpThresh = m_automaticJumpingEnabled ? (uint32_t)std::clamp((int)std::round(3.0f * m_jumpFrequency), 1, 15) : 0;
        uint32_t remaining = (100 > walkThresh) ? (100 - walkThresh) : 25;
        uint32_t idleThresh = walkThresh + (uint32_t)(remaining * 0.45f);
        uint32_t sitThresh = idleThresh + (uint32_t)(remaining * 0.28f);
        uint32_t groomThresh = (m_randomActivitiesEnabled && m_idleAnimationsEnabled) ? (sitThresh + (uint32_t)(remaining * 0.12f)) : sitThresh;
        uint32_t scratchThresh = (m_randomActivitiesEnabled && m_idleAnimationsEnabled) ? (groomThresh + (uint32_t)(remaining * 0.10f)) : groomThresh;

        if (roll < walkThresh) {
            m_state = AnimState::Walk;
            // Wall-aware direction picking:
            if (m_x < minX + 120.0f) {
                m_dir = FacingDirection::Right;
            } else if (m_x > maxX - 120.0f) {
                m_dir = FacingDirection::Left;
            } else {
                // Keep moving forward 60% of the time, 40% turn around for natural wander
                if (randomRange(0, 99) < 40) {
                    m_dir = (m_dir == FacingDirection::Left) ? FacingDirection::Right : FacingDirection::Left;
                }
            }
            float calmMult = m_nightCalmMode ? 0.75f : 1.0f;
            m_vx = ((m_dir == FacingDirection::Left) ? -1.5f : 1.5f) * m_speedMultiplier * calmMult;
            m_stateTimer = (int)randomRange(90, 180); // 1.5s to 3.0s walking
        } else if (roll < idleThresh) {
            m_state = AnimState::Idle;
            m_vx = 0.0f;
            float nightIdle = m_nightCalmMode ? 1.35f : 1.0f;
            m_stateTimer = (int)std::round(randomRange(60, 110) * pauseFactor * m_idleDurationMultiplier * nightIdle);
        } else if (roll < sitThresh) {
            m_state = AnimState::Sit;
            m_vx = 0.0f;
            float nightIdle = m_nightCalmMode ? 1.35f : 1.0f;
            m_stateTimer = (int)std::round(randomRange(80, 130) * pauseFactor * m_idleDurationMultiplier * nightIdle);
        } else if (roll < groomThresh) {
            groom();
        } else if (roll < scratchThresh) {
            scratch();
        } else if (roll < (100 - jumpThresh)) {
            if (m_randomActivitiesEnabled) play();
            else { m_state = AnimState::Idle; m_vx = 0.0f; m_stateTimer = (int)std::round(90 * m_idleDurationMultiplier); }
        } else {
            if (m_automaticJumpingEnabled) jump();
            else { m_state = AnimState::Idle; m_vx = 0.0f; m_stateTimer = (int)std::round(90 * m_idleDurationMultiplier); }
        }
    } else {
        m_state = AnimState::Sleep;
        m_vx = 0.0f;
        m_stateTimer = (int)std::round(300 * m_idleDurationMultiplier);
    }
}

} // namespace cato

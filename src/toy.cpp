#include "toy.h"
#include <cmath>
#include <algorithm>

namespace cato {

static LRESULT CALLBACK toyWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    static bool s_dragging = false;
    static POINT s_dragOffset = {0, 0};
    static POINT s_lastPt = {0, 0};
    static float s_throwVx = 0.0f;
    static float s_throwVy = 0.0f;

    ToyInteractionController* ctrl = reinterpret_cast<ToyInteractionController*>(GetWindowLongPtr(hwnd, GWLP_USERDATA));

    switch (msg) {
        case WM_NCHITTEST: {
            // LaserDot follows the cursor directly and must NEVER block desktop clicks!
            if (ctrl && ctrl->getActiveToyType() == ToyType::LaserDot) {
                return HTTRANSPARENT;
            }
            return HTCLIENT;
        }
        case WM_LBUTTONDOWN: {
            if (ctrl && ctrl->getActiveToyType() == ToyType::LaserDot) return 0;
            s_dragging = true;
            SetCapture(hwnd);
            POINT pt;
            GetCursorPos(&pt);
            s_lastPt = pt;
            s_throwVx = 0.0f;
            s_throwVy = 0.0f;
            RECT rc;
            GetWindowRect(hwnd, &rc);
            s_dragOffset.x = pt.x - rc.left;
            s_dragOffset.y = pt.y - rc.top;
            if (ctrl) {
                ctrl->setDragged(true);
            }
            return 0;
        }
        case WM_MOUSEMOVE: {
            if (s_dragging) {
                POINT pt;
                GetCursorPos(&pt);
                int nx = pt.x - s_dragOffset.x;
                int ny = pt.y - s_dragOffset.y;
                s_throwVx = s_throwVx * 0.4f + (float)(pt.x - s_lastPt.x) * 0.6f;
                s_throwVy = s_throwVy * 0.4f + (float)(pt.y - s_lastPt.y) * 0.6f;
                if (ctrl) {
                    ctrl->setPosition((float)nx, (float)ny);
                }
                SetWindowPos(hwnd, NULL, nx, ny, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
                s_lastPt = pt;
            }
            return 0;
        }
        case WM_LBUTTONUP: {
            if (s_dragging) {
                s_dragging = false;
                ReleaseCapture();
                if (ctrl) {
                    ctrl->setDragged(false);
                    float throwVx = std::clamp(s_throwVx * 0.85f, -14.0f, 14.0f);
                    float throwVy = std::clamp(s_throwVy * 0.85f - 2.0f, -12.0f, 6.0f);
                    ctrl->swat(throwVx, throwVy);
                }
            }
            return 0;
        }
        case WM_CAPTURECHANGED: {
            if (s_dragging) {
                s_dragging = false;
                if (ctrl) {
                    ctrl->setDragged(false);
                }
            }
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

ToyInteractionController::ToyInteractionController() {
    m_buffer.assign(TOY_WIDTH * TOY_HEIGHT, 0);
}

ToyInteractionController::~ToyInteractionController() {
    if (m_hwndToy && IsWindow(m_hwndToy)) {
        DestroyWindow(m_hwndToy);
        m_hwndToy = NULL;
    }
}

void ToyInteractionController::init(HINSTANCE hInstance, HWND parentHwnd) {
    (void)parentHwnd;
    WNDCLASSEXW wc = {0};
    wc.cbSize = sizeof(WNDCLASSEXW);
    wc.lpfnWndProc = toyWndProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = L"CatoToyWindowClass";
    wc.hCursor = LoadCursorW(NULL, IDC_HAND);
    RegisterClassExW(&wc);

    m_hwndToy = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED | WS_EX_NOACTIVATE,
        L"CatoToyWindowClass",
        L"Cato Toy",
        WS_POPUP,
        -1000, -1000, TOY_WIDTH, TOY_HEIGHT,
        NULL, NULL, hInstance, NULL
    );

    if (m_hwndToy) {
        SetWindowLongPtr(m_hwndToy, GWLP_USERDATA, (LONG_PTR)this);
    }

    m_surface = std::make_unique<LayeredSurface>(TOY_WIDTH, TOY_HEIGHT);
}

void ToyInteractionController::spawnToy(ToyType type, float x, float y) {
    m_type = type;
    m_x = x;
    m_y = y;
    m_vx = (type == ToyType::RedBall || type == ToyType::YarnBall) ? 3.5f : 0.0f;
    m_vy = (type == ToyType::RedBall) ? -6.0f : -2.0f;
    m_isDragged = false;
    m_playCooldown = 0;

    if (m_hwndToy) {
        LONG_PTR ex = GetWindowLongPtrW(m_hwndToy, GWL_EXSTYLE);
        if (type == ToyType::LaserDot) {
            SetWindowLongPtrW(m_hwndToy, GWL_EXSTYLE, ex | WS_EX_TRANSPARENT);
        } else {
            SetWindowLongPtrW(m_hwndToy, GWL_EXSTYLE, ex & ~WS_EX_TRANSPARENT);
        }
        ShowWindow(m_hwndToy, (type != ToyType::None) ? SW_SHOWNOACTIVATE : SW_HIDE);
    }
}

void ToyInteractionController::removeToy() {
    m_type = ToyType::None;
    if (m_hwndToy) {
        ShowWindow(m_hwndToy, SW_HIDE);
    }
}

std::wstring ToyInteractionController::getToyName() const {
    switch (m_type) {
        case ToyType::YarnBall:    return L"Yarn Ball";
        case ToyType::RedBall:     return L"Red Bouncy Ball";
        case ToyType::FeatherWand: return L"Feather Toy";
        case ToyType::LaserDot:    return L"Laser Dot";
        case ToyType::None:
        default:                   return L"None";
    }
}

void ToyInteractionController::swat(float impulseX, float impulseY) {
    m_vx = impulseX;
    m_vy = impulseY;
}

void ToyInteractionController::setDragged(bool dragged) {
    m_isDragged = dragged;
    if (dragged) {
        m_vx = 0.0f;
        m_vy = 0.0f;
    }
}

void ToyInteractionController::update(uint64_t tick, float catX, float catY, float desktopFloor, float screenLeft, float screenRight) {
    (void)catX;
    (void)catY;
    if (m_type == ToyType::None || !m_hwndToy) return;

    if (!m_isDragged) {
        if (m_type == ToyType::LaserDot) {
            // Laser dot gently follows cursor with a playful darting jitter
            POINT pt;
            if (GetCursorPos(&pt)) {
                float targetX = (float)pt.x - TOY_WIDTH / 2.0f;
                float targetY = (float)pt.y - TOY_HEIGHT / 2.0f;
                // Add slight cat-laser jitter
                float jitterX = std::sin((float)tick * 0.15f) * 8.0f;
                float jitterY = std::cos((float)tick * 0.18f) * 6.0f;
                m_x += (targetX + jitterX - m_x) * 0.18f;
                m_y += (targetY + jitterY - m_y) * 0.18f;
            }
        } else if (m_type == ToyType::FeatherWand) {
            // Feather floats softly with gentle swaying physics
            m_x += m_vx;
            m_vx *= 0.96f;
            float targetFloor = desktopFloor - TOY_HEIGHT - 6.0f;
            m_y = targetFloor + std::sin((float)tick * 0.09f) * 6.0f;
        } else if (m_physicsEnabled) {
            // Ball physics with gravity & bounce
            m_vy += 0.45f; // Gravity
            m_x += m_vx;
            m_y += m_vy;

            float floorY = desktopFloor - TOY_HEIGHT;
            if (m_y >= floorY) {
                m_y = floorY;
                float baseBounce = (m_type == ToyType::RedBall) ? 0.72f : 0.48f;
                float bounceFactor = std::clamp(baseBounce * (m_bounceIntensity / 0.65f), 0.1f, 0.95f);
                m_vy = -m_vy * bounceFactor;
                if (std::abs(m_vy) < 0.6f) m_vy = 0.0f;
                m_vx *= (m_type == ToyType::RedBall) ? 0.95f : 0.90f; // Friction
            }

            // Screen borders bounce
            if (m_x < screenLeft) {
                m_x = screenLeft;
                m_vx = -m_vx * 0.7f;
            } else if (m_x > screenRight - TOY_WIDTH) {
                m_x = screenRight - TOY_WIDTH;
                m_vx = -m_vx * 0.7f;
            }
        } else {
            // Physics disabled: rest statically on floor
            float floorY = desktopFloor - TOY_HEIGHT;
            m_y = floorY;
            m_vx = 0.0f;
            m_vy = 0.0f;
        }
    }

    // Render toy pixels and present through layered surface
    renderToyPixels(m_buffer, tick);
    if (m_surface) {
        m_surface->present(m_hwndToy, m_buffer.data(), (int)m_x, (int)m_y, 255);
    }
}

void ToyInteractionController::renderToyPixels(std::vector<uint32_t>& buffer, uint64_t tick) {
    std::fill(buffer.begin(), buffer.end(), 0);

    int cx = TOY_WIDTH / 2;
    int cy = TOY_HEIGHT / 2;

    auto setPix = [&](int x, int y, uint32_t argb) {
        if (x >= 0 && x < TOY_WIDTH && y >= 0 && y < TOY_HEIGHT) {
            buffer[y * TOY_WIDTH + x] = argb;
        }
    };

    if (m_type == ToyType::RedBall) {
        // Red Bouncy Ball (radius 10)
        int r = 10;
        for (int dy = -r; dy <= r; ++dy) {
            for (int dx = -r; dx <= r; ++dx) {
                float dist = std::sqrt((float)(dx * dx + dy * dy));
                if (dist <= (float)r) {
                    if (dist > (float)r - 0.9f) {
                        setPix(cx + dx, cy + dy, 0xFF991B1B); // Dark red outline
                    } else if (dx <= -2 && dy <= -2 && dist < 6.0f) {
                        setPix(cx + dx, cy + dy, 0xFFFFFFFF); // Specular highlight
                    } else {
                        setPix(cx + dx, cy + dy, 0xFFEF4444); // Crimson red
                    }
                }
            }
        }
    } else if (m_type == ToyType::YarnBall) {
        // Yarn Ball with woven texture & trailing thread
        int r = 9;
        for (int dy = -r; dy <= r; ++dy) {
            for (int dx = -r; dx <= r; ++dx) {
                float dist = std::sqrt((float)(dx * dx + dy * dy));
                if (dist <= (float)r) {
                    if (dist > (float)r - 0.9f) {
                        setPix(cx + dx, cy + dy, 0xFF9A3412); // Deep amber outline
                    } else if ((dx + dy + (int)(tick / 4)) % 3 == 0) {
                        setPix(cx + dx, cy + dy, 0xFFFDBA74); // Light woven yarn thread
                    } else {
                        setPix(cx + dx, cy + dy, 0xFFF97316); // Vibrant orange yarn
                    }
                }
            }
        }
        // Trailing yarn thread on floor
        for (int i = 0; i < 14; ++i) {
            setPix(cx - r - i, cy + r - (i % 3 == 0 ? 1 : 0), 0xFFFB923C);
        }
    } else if (m_type == ToyType::LaserDot) {
        // High-intensity Glowing Red Laser Dot
        int r = 8;
        for (int dy = -r; dy <= r; ++dy) {
            for (int dx = -r; dx <= r; ++dx) {
                float dist = std::sqrt((float)(dx * dx + dy * dy));
                if (dist <= 2.2f) {
                    setPix(cx + dx, cy + dy, 0xFFFFFFFF); // Pure white laser core
                } else if (dist <= 4.5f) {
                    setPix(cx + dx, cy + dy, 0xFFFF0055); // Intense neon laser red
                } else if (dist <= 7.5f) {
                    setPix(cx + dx, cy + dy, 0x66660014); // Soft glowing halo (premultiplied alpha)
                }
            }
        }
    } else if (m_type == ToyType::FeatherWand) {
        // Striped Wand + Fluttering Feathers
        // Wand stick
        for (int i = 0; i < 16; ++i) {
            setPix(cx - 8 + i, cy + 8 - i, 0xFFD97706); // Wooden stick
        }
        // Feathers at tip
        int tipX = cx + 8;
        int tipY = cy - 8;
        for (int dy = -6; dy <= 6; ++dy) {
            for (int dx = -4; dx <= 4; ++dx) {
                if (std::abs(dx) + std::abs(dy) <= 7) {
                    uint32_t col = (dy < 0) ? 0xFF38BDF8 : 0xFFF472B6; // Sky blue & soft pink feathers
                    setPix(tipX + dx, tipY + dy, col);
                }
            }
        }
    }
}

} // namespace cato

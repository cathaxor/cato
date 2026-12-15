#pragma once
#include <windows.h>
#include <cstdint>
#include <string>
#include <vector>
#include <memory>
#include "window_surface.h"

namespace cato {

enum class ToyType {
    None = 0,
    YarnBall = 1,
    RedBall = 2,
    FeatherWand = 3,
    LaserDot = 4
};

class ToyInteractionController {
public:
    ToyInteractionController();
    ~ToyInteractionController();

    void init(HINSTANCE hInstance, HWND parentHwnd);
    void update(uint64_t tick, float catX, float catY, float desktopFloor, float screenLeft, float screenRight);

    void spawnToy(ToyType type, float x, float y);
    void removeToy();

    ToyType getActiveToyType() const { return m_type; }
    std::wstring getToyName() const;

    bool isActive() const { return m_type != ToyType::None; }
    float getX() const { return m_x; }
    float getY() const { return m_y; }
    float getVx() const { return m_vx; }
    float getVy() const { return m_vy; }

    void swat(float impulseX, float impulseY);

    bool isAutoInteractionEnabled() const { return m_autoInteractionEnabled; }
    void setAutoInteractionEnabled(bool en) { m_autoInteractionEnabled = en; }
    float getInteractionFrequency() const { return m_interactionFrequency; }
    void setInteractionFrequency(float freq) { m_interactionFrequency = freq; }

    bool isPhysicsEnabled() const { return m_physicsEnabled; }
    void setPhysicsEnabled(bool en) { m_physicsEnabled = en; }
    float getBounceIntensity() const { return m_bounceIntensity; }
    void setBounceIntensity(float b) { m_bounceIntensity = (b >= 0.1f && b <= 2.0f) ? b : 0.65f; }

    HWND getHwnd() const { return m_hwndToy; }
    void setDragged(bool dragged);
    bool isDragged() const { return m_isDragged; }
    void setPosition(float x, float y) { m_x = x; m_y = y; }

    static const int TOY_WIDTH = 48;
    static const int TOY_HEIGHT = 48;

private:
    void renderToyPixels(std::vector<uint32_t>& buffer, uint64_t tick);

    ToyType m_type = ToyType::None;
    float m_x = 0.0f;
    float m_y = 0.0f;
    float m_vx = 0.0f;
    float m_vy = 0.0f;
    bool m_isDragged = false;
    bool m_autoInteractionEnabled = true;
    float m_interactionFrequency = 1.0f;
    bool m_physicsEnabled = true;
    float m_bounceIntensity = 0.65f;

    HWND m_hwndToy = NULL;
    std::unique_ptr<LayeredSurface> m_surface;
    std::vector<uint32_t> m_buffer;

    int m_playCooldown = 0;
};

} // namespace cato

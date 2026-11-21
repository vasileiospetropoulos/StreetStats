#include "input/InputManager.h"

namespace StreetStats {

bool InputManager::UpdateToggleKey(const bool isDown) noexcept {
    const bool pressed = isDown && !wasDown_;
    wasDown_ = isDown;
    return pressed;
}

void InputManager::Reset() noexcept {
    wasDown_ = false;
}

} // namespace StreetStats

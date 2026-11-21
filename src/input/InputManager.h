#pragma once

namespace StreetStats {

class InputManager {
public:
    [[nodiscard]] bool UpdateToggleKey(bool isDown) noexcept;
    void Reset() noexcept;

private:
    bool wasDown_ = false;
};

} // namespace StreetStats

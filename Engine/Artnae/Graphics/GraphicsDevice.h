#pragma once

#include <Window/Window.h>

#include <memory>
#include <string>

namespace Artnae
{
    class GraphicsDevice
    {
    public:
        GraphicsDevice();
        ~GraphicsDevice();

        GraphicsDevice(const GraphicsDevice&) = delete;
        GraphicsDevice& operator=(const GraphicsDevice&) = delete;

        [[nodiscard]] bool Create(Window& window, std::string* error = nullptr);
        void Destroy() noexcept;
        [[nodiscard]] bool IsReady() const noexcept;
        [[nodiscard]] bool GetDrawableSize(int& width, int& height) const noexcept;
        [[nodiscard]] bool Present() noexcept;

    private:
        struct Impl;
        std::unique_ptr<Impl> m_Impl;
    };
}

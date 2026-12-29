#pragma once


namespace salf::thread {
    void affinityInit() noexcept;
    void affinityShutdown() noexcept;

    void reservePCore(int count = 1) noexcept;
    [[nodiscard]] int reserveOptionalPCore() noexcept;
    void reserveECore(int count = 1) noexcept;
    void affinityFinalize() noexcept;

    void waitAndApplyPCores() noexcept;
    void waitAndApplyOptionalPCores(int ticket) noexcept;
    void waitAndApplyECores() noexcept;
}

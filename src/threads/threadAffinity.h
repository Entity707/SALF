#pragma once


namespace salf::thread {
    void affinityInit() noexcept;
    void affinityShutdown() noexcept;

    void reservePCore(int count = 1) noexcept;
    void reserveECore(int count = 1) noexcept;
    void affinityFinalize() noexcept;

    void waitAndApplyPCores() noexcept;
    void waitAndApplyECores() noexcept;
}

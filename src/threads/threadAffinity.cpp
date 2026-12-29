#include "threadAffinity.h"

#include <atomic>
#include <hwloc.h>
#include <hwloc/bitmap.h>
#include <hwloc/cpukinds.h>
#include <hwloc/cpukinds.h>
#include <hwloc/bitmap.h>

#include "util/log.h"

namespace {
    hwloc_topology_t topology;
    hwloc_bitmap_t pCores;
    hwloc_bitmap_t eCores;
    int sparePCores = 0;
    std::atomic_int reservedPCores{0};
    std::atomic_int optionalPCores{0};
    std::atomic_int reservedECores{0};
    std::atomic_bool finalized{false};
}

namespace salf::thread {
    void affinityInit() noexcept {
        if (topology) return;

        reservedPCores.store(0, std::memory_order_relaxed);
        optionalPCores.store(0, std::memory_order_relaxed);
        reservedECores.store(0, std::memory_order_relaxed);
        sparePCores = 0;
        finalized = false;

        if (hwloc_topology_init(&topology) != 0) {
            topology = nullptr;
            return;
        }
        if (hwloc_topology_load(topology) != 0) {
            hwloc_topology_destroy(topology);
            topology = nullptr;
            return;
        }
        int cpuKinds = hwloc_cpukinds_get_nr(topology, 0);
        if (cpuKinds > 1) {
            eCores = hwloc_bitmap_alloc();
            pCores = hwloc_bitmap_alloc();
            hwloc_bitmap_t temp = hwloc_bitmap_alloc();

            if (eCores && pCores && temp) {
                for (int i = 0; i < cpuKinds - 1; i++) {
                    if (hwloc_cpukinds_get_info(topology, i, temp, nullptr, nullptr, nullptr, 0) == 0) {
                        hwloc_bitmap_or(eCores, eCores, temp);
                    }
                }
                if (hwloc_cpukinds_get_info(topology, cpuKinds - 1, pCores, nullptr, nullptr, nullptr, 0)) {
                    hwloc_bitmap_free(pCores);
                    pCores = nullptr;
                }
            }
            else {
                if (eCores) {
                    hwloc_bitmap_free(eCores);
                    eCores = nullptr;
                }
                if (pCores) {
                    hwloc_bitmap_free(pCores);
                    pCores = nullptr;
                }
            }
            if (temp) hwloc_bitmap_free(temp);
        }
    }

    void reservePCore(int count) noexcept {
        if (count > 0) reservedPCores.fetch_add(count, std::memory_order_relaxed);
    }

    int reserveOptionalPCore() noexcept {
        return optionalPCores.fetch_add(1, std::memory_order_relaxed);
    }

    void reserveECore(int count) noexcept {
        if (count > 0) reservedECores.fetch_add(count, std::memory_order_relaxed);
    }

    void affinityFinalize() noexcept {
        if (!topology || finalized) return;
        int requiredPCores = reservedPCores.load(std::memory_order_relaxed);
        int requiredECores = reservedECores.load(std::memory_order_relaxed);
        int availablePCores = 0;
        if (pCores) {
            availablePCores = hwloc_get_nbobjs_inside_cpuset_by_type(topology, pCores, HWLOC_OBJ_CORE);
            if (availablePCores < requiredPCores) {
                hwloc_bitmap_free(pCores);
                pCores = nullptr;
            }
            else {
                sparePCores = availablePCores - requiredPCores;
            }
        }
        if (eCores) {
            int availableECores = hwloc_get_nbobjs_inside_cpuset_by_type(topology, eCores, HWLOC_OBJ_CORE);
            if (requiredECores == 0 || availableECores < requiredECores) {
                hwloc_bitmap_free(eCores);
                eCores = nullptr;
            }
        }
        finalized.store(true, std::memory_order_release);
        finalized.notify_all();
        logInfo(util::LogType::PERFORMANCE, "affinity: {} P cores available, {} required, {} spare, P pinning {}",
                availablePCores, requiredPCores, sparePCores, pCores ? "on" : "off");
    }

    void waitAndApplyPCores() noexcept {
        if (!topology) return;
        finalized.wait(false, std::memory_order_acquire);
        if (pCores) {
            hwloc_set_cpubind(topology, pCores, HWLOC_CPUBIND_THREAD);
        }
    }

    void waitAndApplyOptionalPCores(int ticket) noexcept {
        if (!topology) return;
        finalized.wait(false, std::memory_order_acquire);
        if (pCores && ticket < sparePCores) {
            hwloc_set_cpubind(topology, pCores, HWLOC_CPUBIND_THREAD);
        }
    }


    void waitAndApplyECores() noexcept {
        if (!topology) return;
        finalized.wait(false, std::memory_order_acquire);
        if (eCores) {
            hwloc_set_cpubind(topology, eCores, HWLOC_CPUBIND_THREAD);
        }
    }

    void affinityShutdown() noexcept {
        if (eCores) {
            hwloc_bitmap_free(eCores);
            eCores = nullptr;
        }
        if (pCores) {
            hwloc_bitmap_free(pCores);
            pCores = nullptr;
        }
        if (topology) {
            hwloc_topology_destroy(topology);
            topology = nullptr;
        }
        finalized = false;
    }
}

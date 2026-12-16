#pragma once
#include <taskflow/taskflow.hpp>
#include <cstdint>

#include "thread.h"
#include "moodyCamel/concurrentqueue.h"

namespace salf::thread {
    struct FrameRateData {
        int64_t frameStart;
        int64_t frameEnd;
        int64_t fence;
        int64_t acquire;
        int64_t record;
        int64_t submit;
        int64_t present;
        int64_t swapchain;
    };

    struct TickRateData {
        int64_t tickStart;
        int64_t tickEnd;
    };

    struct PollRateData {
        int64_t pollStart;
        int64_t pollEnd;
    };

    struct Metric {
        double metric;
        double metric1;
        double metric01;
        double metric95;
        double metric99;
        double metricTime;
        double metricTime1;
        double metricTime01;
        double metricTime95;
        double metricTime99;
        double percentBudget;
        double percentBudget1;
        double percentBudget01;
        double percentBudget95;
        double percentBudget99;
    };

    struct SubMetric {
        double metric;
        double metric1;
        double metric01;
        double metric95;
        double metric99;
        double percentTotal;
    };

    struct Metrics {
        Metric frame;
        Metric tick;
        Metric poll;
    };

    namespace detail {
        constexpr int FRAME_STAGE_COUNT = 6;
        constexpr const char* FRAME_STAGE_NAMES[FRAME_STAGE_COUNT] = {
            "fence", "acquire", "record", "submit", "present", "swapchain"
        };

        constexpr int POLL_STAGE_COUNT = 0;
        constexpr const char* POLL_STAGE_NAMES[POLL_STAGE_COUNT] = {};

        struct Tail {
            double low1Percent;
            double low01Percent;
            double percentile95;
            double percentile99;
        };

        constexpr Tail EMPTY_TAIL{};

        constexpr int64_t ONE_SECOND_NS = 1000000000LL;

        constexpr int64_t CALCULATION_INTERVAL_NS = 200000000LL; //200ms

        constexpr int64_t LOG_INTERVAL_NS = 2000000000LL; //2s

        constexpr int64_t TAIL_INTERVAL_NS = 500000000LL; //500ms

        // history
        // if is older than 20 secs, remove
        // if more than 20k entries:
        // remove the oldest entry until either there is 20k entries or
        // the oldest entry is younger than 10 seconds
        constexpr int64_t HARD_AGE_CAP_NS = 20000000000LL;
        constexpr int64_t SOFT_AGE_CAP_NS = 10000000000LL;
        constexpr int MAX_ENTRIES = 20000;

        constexpr Metric EMPTY_METRIC{};
        constexpr SubMetric EMPTY_SUBMETRIC{};
        constexpr double targetTps = 13.3333;
        constexpr double targetPPS = 500;

        constexpr int TICK = 0;
        constexpr int TICK_INTERVAL = 1;
        constexpr int TICK_CHANNEL_COUNT = 2;

        class Series {
        public :
            std::vector<int64_t> ends;
            std::vector<std::vector<int64_t>> values;

            void evict(int64_t referenceTime) {
                auto entryCount = ends.size();
                int evictCount = 0;
                while (evictCount < entryCount) {
                    int64_t age = referenceTime - ends[evictCount];
                    if (age > HARD_AGE_CAP_NS || (entryCount - evictCount > MAX_ENTRIES && age > SOFT_AGE_CAP_NS)) {
                        evictCount++;
                    }
                    else {
                        break;
                    }
                }
                if (evictCount > 0) {
                    ends.erase(ends.begin(), ends.begin() + evictCount);
                    for (auto& channelValues : values) {
                        channelValues.erase(channelValues.begin(), channelValues.begin() + evictCount);
                    }
                }
            }

            int recentStart(int64_t referenceTime) {
                int index = ends.size();
                while (index > 0 && referenceTime - ends[index - 1] <= ONE_SECOND_NS) {
                    index--;
                }
                return index;
            }

            void clear() {
                ends.clear();
                for (auto& channelValues : values) channelValues.clear();
            }
        };
    }
}

class ThreadProfiler {
public:
    ThreadProfiler() {
        lastLog = salf::thread::detail::getTime();
        lastSchedule.store(lastLog, std::memory_order_relaxed);
        tickTails.fill(salf::thread::detail::EMPTY_TAIL);
        frames.values.resize(2);
        ticks.values.resize(salf::thread::detail::TICK_CHANNEL_COUNT);
        polls.values.resize(2);
    }

    void shutdown();

    static ThreadProfiler& getInstance();

    void setTargetFps(double fps);

    salf::thread::Metrics getMetrics();

    void submitFrameData(const salf::thread::FrameRateData& frameData);

    void submitTickData(const salf::thread::TickRateData& tickData);

    void submitPollData(const salf::thread::PollRateData& pollData);

    void clearHistory();

private:
    moodycamel::ConcurrentQueue<salf::thread::FrameRateData> frameQueue; //TODO: figure out if i can use a spsc
    moodycamel::ConcurrentQueue<salf::thread::TickRateData> tickQueue;
    moodycamel::ConcurrentQueue<salf::thread::PollRateData> pollQueue;
    double targetFps = 0;
    int64_t lastLog = 0;
    std::atomic_int64_t lastSchedule{0};
    salf::thread::Metrics metrics = {};
    salf::thread::detail::Series frames = {};
    salf::thread::detail::Series ticks = {};
    salf::thread::detail::Series polls = {};
    int64_t prevFrameStart = 0;
    bool hasPrevFrame = false;
    int64_t prevTickStart = 0;
    bool hasPrevTick = false;
    int64_t prevPollStart = 0;
    bool hasPrevPoll = false;
    int64_t latestTime = -1;

    salf::thread::detail::Tail frameTail = salf::thread::detail::EMPTY_TAIL;
    salf::thread::detail::Tail frameWorkTail = salf::thread::detail::EMPTY_TAIL;
    salf::thread::detail::Tail pollTail = salf::thread::detail::EMPTY_TAIL;
    salf::thread::detail::Tail pollWorkTail = salf::thread::detail::EMPTY_TAIL;
    std::array<salf::thread::detail::Tail, salf::thread::detail::TICK_CHANNEL_COUNT> tickTails = {};
    int64_t lastTailRefresh = 0;
    bool hasTails = false;
    std::vector<int64_t> sortBuffer{};
    std::array<std::vector<int64_t>, salf::thread::detail::FRAME_STAGE_COUNT> frameStageSamples;
    int64_t frameSpikeCount = 0;
    int64_t frameSevereSpikeCount = 0;
    int64_t worstFrame = 0;
    double workEma = 0;

    std::array<std::vector<int64_t>, salf::thread::detail::POLL_STAGE_COUNT> pollStageSamples;
    int64_t pollSpikeCount = 0;
    int64_t pollSevereSpikeCount = 0;
    int64_t worstPoll = 0;

    std::atomic_bool running{true};
    void logStagesAndReset();
    void scheduleCalculationIfDue();
    void calculateMetrics();
    void logMetricsIfDue();
    void calculate();
    void drainQueues();
    void clearHistoryNow();
    salf::thread::Metric metric(salf::thread::detail::Series series, int channel, int from, double targetRate,
                                salf::thread::detail::Tail tail);
    salf::thread::SubMetric subMetric(int channel, int from, salf::thread::detail::Tail tail);
    salf::thread::detail::Tail computeTail(std::vector<int64_t>& values);
    tf::Executor executor{1};
};

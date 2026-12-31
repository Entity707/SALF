#pragma once
#include <taskflow/taskflow.hpp>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <vector>

#include "moodyCamel/concurrentqueue.h"

/*
 * adding a stage
 *   1. Add an int64_t field (duration in ns) to that loop's data struct.
 *   2. Add a {"name", &Struct::field} row to that loop's stage table.
 *
 * adding a loop
 *   1. Add a data struct with its start/end times, and a stage table.
 *   2. Add a Metric field to Metrics.
 *   3. Add an id to ChannelId.
 *   4. Add a row to ThreadProfiler::channels, in the same position as the id.
 *   5. Add a submit...Data() method, like the existing ones.
 *
 * frequency
 *   fixed target rate: set targetRate (per second).
 *   uncapped: target rate 0
 *   events: targetRate 0, eventDriven true
 */

namespace salf::thread {
    // data submitted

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

    struct UIRateData {
        int64_t uiStart;
        int64_t uiEnd;
    };

    // results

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

    struct Metrics {
        Metric frame;
        Metric tick;
        Metric ui;
        Metric poll;
    };

    namespace detail {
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
        constexpr int64_t EVENT_AGE_CAP_NS = 6000000000LL;
        constexpr int MAX_ENTRIES = 20000;

        constexpr double targetTps = 13.3333;
        constexpr double targetUIPS = 120;

        template <typename Data>
        struct Stage {
            const char* name;
            int64_t Data::* duration;
        };

        inline constexpr Stage<FrameRateData> FRAME_STAGES[] = {
            {"fence", &FrameRateData::fence},
            {"acquire", &FrameRateData::acquire},
            {"record", &FrameRateData::record},
            {"submit", &FrameRateData::submit},
            {"present", &FrameRateData::present},
            {"swapchain", &FrameRateData::swapchain},
        };

        inline constexpr std::array<Stage<TickRateData>, 0> TICK_STAGES{};
        inline constexpr std::array<Stage<PollRateData>, 0> POLL_STAGES{};
        inline constexpr std::array<Stage<UIRateData>, 0> UI_STAGES{};

        //needs to match order in channels
        enum ChannelId : std::size_t {
            FRAME_CHANNEL,
            TICK_CHANNEL,
            UI_CHANNEL,
            POLL_CHANNEL,
            CHANNEL_COUNT
        };

        constexpr std::size_t MAX_STAGES = 16;

        struct Sample {
            int64_t start;
            int64_t end;
            std::array<int64_t, MAX_STAGES> stages;
        };

        template <typename Data, typename Stages>
        Sample makeSample(const Data& data, int64_t start, int64_t end, const Stages& stages) {
            static_assert(sizeof(Stages) <= MAX_STAGES * sizeof(Stage<Data>), "Raise MAX_STAGES");
            Sample sample{start, end, {}};
            std::size_t index = 0;
            for (const Stage<Data>& stage : stages) sample.stages[index++] = data.*stage.duration;
            return sample;
        }

        template <typename Stages>
        std::vector<const char*> stageNames(const Stages& stages) {
            std::vector<const char*> names;
            for (const auto& stage : stages) names.push_back(stage.name);
            return names;
        }

        struct Tail {
            double low1Percent;
            double low01Percent;
            double percentile95;
            double percentile99;
        };

        struct Series {
            std::vector<int64_t> ends;
            std::vector<int64_t> intervals;
            std::vector<int64_t> works;

            void add(int64_t end, int64_t interval, int64_t work);
            void evict(int64_t referenceTime, int64_t maxAge);
            [[nodiscard]] std::size_t recentStart(int64_t referenceTime) const;
            void clear();
        };

        struct ChannelConfig {
            const char* name;
            const char* rateName;
            Metric Metrics::* output;
            double targetRate;
            bool trackSpikes;
            std::vector<const char*> stageNames;
            bool eventDriven = false;
        };

        class Channel {
        public:
            Channel(ChannelConfig config);

            void submit(const Sample& sample) {
                queue.enqueue(sample);
            }

            void setTargetRate(double rate) {
                targetRate.store(rate, std::memory_order_relaxed);
            }

            void drain(int64_t& latestTime);

            void evict(int64_t referenceTime) {
                series.evict(referenceTime, config.eventDriven ? EVENT_AGE_CAP_NS : HARD_AGE_CAP_NS);
            }

            void refreshTails();
            void computeMetric(int64_t referenceTime, Metrics& out) const;
            void logSummary(const Metrics& metrics) const;
            void logStagesAndReset();
            void clear();

        private:
            void record(const Sample& sample);
            void countSpike(int64_t work);
            void resetSpikes();

            ChannelConfig config;
            std::atomic<double> targetRate;
            moodycamel::ConcurrentQueue<Sample> queue; //TODO: figure out if i can use a spsc
            Series series;

            int64_t prevStart = 0;
            bool hasPrev = false;

            Tail intervalTail{};
            Tail workTail{};
            std::vector<int64_t> sortBuffer;

            std::vector<std::vector<int64_t>> stageSamples;
            std::vector<double> stageFractionSums;
            int64_t spikeCount = 0;
            int64_t severeSpikeCount = 0;
            int64_t worst = 0;
            double workEma = 0;
        };
    }

    class ThreadProfiler {
    public:
        ThreadProfiler();

        void shutdown();

        static ThreadProfiler& getInstance();

        void setTargetFps(double fps);

        Metrics getMetrics();

        void submitFrameData(const FrameRateData& frameData);

        void submitTickData(const TickRateData& tickData);

        void submitPollData(const PollRateData& pollData);

        void submitUIData(const UIRateData& uiData);

        void clearHistory();

    private:
        //needs to match order in channelsID
        std::array<detail::Channel, detail::CHANNEL_COUNT> channels{
            {
                {{"Frame", "FPS", &Metrics::frame, 0, true, stageNames(detail::FRAME_STAGES)}},
                {{"Tick", "TPS", &Metrics::tick, detail::targetTps, true, stageNames(detail::TICK_STAGES)}},
                {{"UI", "UIPS", &Metrics::ui, detail::targetUIPS, true, stageNames(detail::UI_STAGES)}},
                {{"Poll", "PPS", &Metrics::poll, 0, false, stageNames(detail::POLL_STAGES), true}},
            }
        };

        int64_t lastLog = 0;
        std::atomic_int64_t lastSchedule{0};
        Metrics metrics = {};
        std::mutex metricsMutex;
        int64_t latestTime = -1;
        int64_t lastTailRefresh = 0;
        bool hasTails = false;
        std::atomic_bool running{true};

        void scheduleCalculationIfDue();
        void calculateMetrics();
        void logMetricsIfDue();
        void calculate();
        void clearHistoryNow();
        void publishMetrics(const Metrics& next);

        tf::Executor executor{1};
    };
}

#include "threadProfiler.h"

#include "util/log.h"

namespace {
    double toPerSecond(double duration) {
        if (duration <= 0) return 0;
        return 1000000000.0 / duration;
    }

    double percentOf(double valueMs, double budgetMs) {
        return budgetMs > 0 ? (valueMs / budgetMs) * 100.0 : 0;
    }

    void logMetric(std::string_view name, std::string_view rateName, salf::thread::Metric snapshot) {
        salf::util::logInfo(
            salf::util::LogType::PERFORMANCE,
            "{}: {:.3f} {} (1% low:{:.3f} 0.1% low:{:.3f} 95th percentile:{:.3f} 99th percentile:{:.3f}) {:.3f} ms (1% low:{:.3f} 0.1% low:{:.3f} 95th percentile:{:.3f} 99th percentile:{:.3f}) {:.3f}% of budget (1% low:{:.3f}% 0.1% low:{:.3f}% 95th percentile:{:.3f}% 99th percentile:{:.3f}%)",
            name,
            snapshot.metric, rateName, snapshot.metric1, snapshot.metric01, snapshot.metric95,
            snapshot.metric99,
            snapshot.metricTime, snapshot.metricTime1, snapshot.metricTime01, snapshot.metricTime95,
            snapshot.metricTime99,
            snapshot.percentBudget, snapshot.percentBudget1, snapshot.percentBudget01, snapshot.percentBudget95,
            snapshot.percentBudget99);
    }

    void logSubMetric(std::string_view name, salf::thread::SubMetric snapshot) {
        salf::util::logInfo(
            salf::util::LogType::PERFORMANCE,
            "{}: {:.3f} ms ({:.3f}% of tick) (1% low:{:.3f} 0.1% low:{:.3f} 95th percentile:{:.3f} 99th percentile:{:.3f})",
            name,
            snapshot.metric, snapshot.percentTotal, snapshot.metric1, snapshot.metric01, snapshot.metric95,
            snapshot.metric99);
    }

    double averageTail(int64_t sorted[], size_t count, double percentileCutoff) {
        int startIndex = std::min<double>((count * percentileCutoff), count - 1);
        int64_t sum = 0;
        for (int index = startIndex; index < count; index++) {
            sum += sorted[index];
        }
        return static_cast<double>(sum) / (count - startIndex);
    }
}

void salf::thread::ThreadProfiler::scheduleCalculationIfDue() {
    int64_t now = detail::getTime();
    int64_t last = lastSchedule;
    if (now - last < detail::CALCULATION_INTERVAL_NS) return;
    if (!lastSchedule.compare_exchange_strong(last, now)) return;
    executor.async([this]() {
        calculateMetrics();
    });
}

void salf::thread::ThreadProfiler::calculateMetrics() {
    calculate();
    logMetricsIfDue();
}

void salf::thread::ThreadProfiler::logMetricsIfDue() {
    if (detail::getTime() - lastLog > detail::LOG_INTERVAL_NS) {
        lastLog = detail::getTime();
        Metrics snapshot = metrics;
        logMetric("Frame", "FPS", snapshot.frame);
        logMetric("Tick", "TPS", snapshot.tick);
        logMetric("Poll", "PPS", snapshot.poll);
        logStagesAndReset();
        // logSubMetric("Physics", snapshot.physics());
        // logSubMetric("Spatial partition", snapshot.spatialPartition());
        // logSubMetric("Entity", snapshot.entity());
        // logSubMetric("Input", snapshot.input());
    }
}

void salf::thread::ThreadProfiler::logStagesAndReset() {
    for (int i = 0; i < detail::FRAME_STAGE_COUNT; i++) {
        auto& samples = frameStageSamples[i];
        if (samples.empty()) continue;
        std::sort(samples.begin(), samples.end());
        if (samples.back() == 0) {
            samples.clear();
            continue;
        }
        double sum = 0;
        for (int64_t sample : samples) sum += sample;
        salf::util::logInfo(
            util::LogType::PERFORMANCE, "{}: avg {:.3f} ms p99 {:.3f} ms max {:.3f} ms",
            detail::FRAME_STAGE_NAMES[i], sum / samples.size() / 1e6,
            samples[static_cast<size_t>(samples.size() * 0.99)] / 1e6, samples.back() / 1e6);
        samples.clear();
    }
    salf::util::logInfo(salf::util::LogType::PERFORMANCE, "Frame Spikes: {} minor, {} severe, worst frame {:.3f} ms",
                        frameSpikeCount, frameSevereSpikeCount, worstFrame / 1e6);
    for (int i = 0; i < detail::POLL_STAGE_COUNT; i++) {
        auto& samples = pollStageSamples[i];
        if (samples.empty()) continue;
        std::sort(samples.begin(), samples.end());
        if (samples.back() == 0) {
            samples.clear();
            continue;
        }
        double sum = 0;
        for (int64_t sample : samples) sum += sample;
        salf::util::logInfo(
            util::LogType::PERFORMANCE, "{}: avg {:.3f} ms p99 {:.3f} ms max {:.3f} ms",
            detail::POLL_STAGE_NAMES[i], sum / samples.size() / 1e6,
            samples[static_cast<size_t>(samples.size() * 0.99)] / 1e6, samples.back() / 1e6);
        samples.clear();
    }

    salf::util::logInfo(salf::util::LogType::PERFORMANCE, "Poll Spikes: {} minor, {} severe, worst frame {:.3f} ms",
                        pollSpikeCount, pollSevereSpikeCount, worstPoll / 1e6);
    frameSpikeCount = 0;
    frameSevereSpikeCount = 0;
    worstFrame = 0;
    pollSpikeCount = 0;
    pollSevereSpikeCount = 0;
    worstPoll = 0;
}


void salf::thread::ThreadProfiler::calculate() {
    drainQueues();
    if (latestTime == -1) return;
    int64_t referenceTime = latestTime;

    frames.evict(referenceTime);
    ticks.evict(referenceTime);
    polls.evict(referenceTime);

    if (!hasTails || referenceTime - lastTailRefresh >= detail::TAIL_INTERVAL_NS) {
        frameTail = computeTail(frames.values[0]);
        frameWorkTail = computeTail(frames.values[1]);

        for (int channel = 0; channel < detail::TICK_CHANNEL_COUNT; channel++) {
            tickTails[channel] = computeTail(ticks.values[channel]);
        }
        lastTailRefresh = referenceTime;
        hasTails = true;

        pollTail = computeTail(polls.values[0]);
        pollWorkTail = computeTail(polls.values[1]);
    }

    int frameFrom = frames.recentStart(referenceTime);
    int tickFrom = ticks.recentStart(referenceTime);
    int pollFrom = polls.recentStart(referenceTime);

    Metric pacingMetric = metric(frames, 0, frameFrom, targetFps, frameTail);
    Metric workMetric = metric(frames, 1, frameFrom, targetFps, frameWorkTail);
    Metric frameMetric = workMetric;
    frameMetric.metric = pacingMetric.metric;
    frameMetric.metric1 = pacingMetric.metric1;
    frameMetric.metric01 = pacingMetric.metric01;
    frameMetric.metric95 = pacingMetric.metric95;
    frameMetric.metric99 = pacingMetric.metric99;

    pacingMetric = metric(polls, 0, pollFrom, detail::targetPPS, pollTail);
    workMetric = metric(polls, 1, pollFrom, detail::targetPPS, pollWorkTail);
    Metric pollMetric = workMetric;
    pollMetric.metric = pacingMetric.metric;
    pollMetric.metric1 = pacingMetric.metric1;
    pollMetric.metric01 = pacingMetric.metric01;
    pollMetric.metric95 = pacingMetric.metric95;
    pollMetric.metric99 = pacingMetric.metric99;

    Metric tickPacing = metric(ticks, detail::TICK_INTERVAL, tickFrom,
                                             detail::targetTps,
                                             tickTails[detail::TICK_INTERVAL]);
    Metric tickWork = metric(ticks, detail::TICK, tickFrom,
                                           detail::targetTps,
                                           tickTails[detail::TICK]);
    Metric tickMetric = tickWork;
    tickMetric.metric = tickPacing.metric;
    tickMetric.metric1 = tickPacing.metric1;
    tickMetric.metric01 = tickPacing.metric01;
    tickMetric.metric95 = tickPacing.metric95;
    tickMetric.metric99 = tickPacing.metric99;
    metrics = {
        frameMetric,
        tickMetric,
        pollMetric
        // subMetric(PHYSICS, tickFrom, tickTails[PHYSICS]),
        // subMetric(SPATIAL_PARTITION, tickFrom, tickTails[SPATIAL_PARTITION]),
        // subMetric(ENTITY, tickFrom, tickTails[ENTITY]),
        // subMetric(INPUT, tickFrom, tickTails[INPUT]));
    };
}

void salf::thread::ThreadProfiler::drainQueues() {
    FrameRateData frameData{};
    while (frameQueue.try_dequeue(frameData)) {
        const int64_t stages[detail::FRAME_STAGE_COUNT] = {
            frameData.fence, frameData.acquire, frameData.record, frameData.submit, frameData.present,
            frameData.swapchain
        };
        for (int i = 0; i < detail::FRAME_STAGE_COUNT; i++) {
            frameStageSamples[i].push_back(stages[i]);
        }

        const int64_t work = frameData.frameEnd - frameData.frameStart;
        worstFrame = std::max(worstFrame, work);

        const bool capped = targetFps > 0;
        const double ref = capped ? 1000000000.0 / targetFps : workEma;
        const double minorMult = capped ? 1.0 : 2.0;
        const double severeMult = capped ? 2.0 : 4.0;
        if (ref > 0) {
            if (work > ref * severeMult) frameSevereSpikeCount++;
            else if (work > ref * minorMult) frameSpikeCount++;
        }
        workEma = workEma == 0 ? work : workEma * 0.98 + work * 0.02;

        if (hasPrevFrame) {
            frames.ends.push_back(frameData.frameEnd);
            frames.values[0].push_back(frameData.frameStart - prevFrameStart);
            frames.values[1].push_back(frameData.frameEnd - frameData.frameStart);
        }
        prevFrameStart = frameData.frameStart;
        hasPrevFrame = true;
        latestTime = std::max(latestTime, frameData.frameEnd);
    }

    TickRateData tickData{};
    while (tickQueue.try_dequeue(tickData)) {
        if (hasPrevTick) {
            ticks.ends.push_back(tickData.tickEnd);
            ticks.values[detail::TICK].push_back(tickData.tickEnd - tickData.tickStart);
            ticks.values[detail::TICK_INTERVAL].push_back(tickData.tickStart - prevTickStart);
        }
        // ticks.values[PHYSICS].add(tickData.physicsTime());
        // ticks.values[SPATIAL_PARTITION].add(tickData.spatialPartitionTime());
        // ticks.values[ENTITY].add(tickData.entityTime());
        // ticks.values[INPUT].add(tickData.inputTime());
        prevTickStart = tickData.tickStart;
        hasPrevTick = true;
        latestTime = std::max(latestTime, tickData.tickEnd);
    }

    PollRateData pollData{};
    while (pollQueue.try_dequeue(pollData)) {
        const int64_t stages[detail::POLL_STAGE_COUNT] = {};
        for (int i = 0; i < detail::POLL_STAGE_COUNT; i++) {
            pollStageSamples[i].push_back(stages[i]);
        }

        const int64_t work = pollData.pollEnd - pollData.pollStart;
        worstPoll = std::max(worstPoll, work);

        constexpr double ref = 1000000000.0 / detail::targetPPS;
        if constexpr (ref > 0) {
            if (constexpr double severeMult = 2.0; work > ref * severeMult) pollSevereSpikeCount++;
            else if (constexpr double minorMult = 1.0; work > ref * minorMult) pollSpikeCount++;
        }

        if (hasPrevPoll) {
            polls.ends.push_back(pollData.pollEnd);
            polls.values[0].push_back(pollData.pollStart - prevPollStart);
            polls.values[1].push_back(pollData.pollEnd - pollData.pollStart);
        }
        prevPollStart = pollData.pollStart;
        hasPrevPoll = true;
        latestTime = std::max(latestTime, pollData.pollEnd);
    }
}

salf::thread::Metric salf::thread::ThreadProfiler::metric(detail::Series series, int channel, int from,
                                                          double targetRate, detail::Tail tail) {
    int entryCount = series.ends.size();
    if (entryCount == 0) return detail::EMPTY_METRIC;

    std::vector<int64_t> channelValues = series.values[channel];
    int recentCount = entryCount - from;

    double average = 0;
    for (int index = from; index < entryCount; index++) {
        average += channelValues[index];
    }
    if (recentCount > 0) average /= recentCount;

    int64_t span = recentCount > 1 ? series.ends[entryCount - 1] - series.ends[from] : 0;
    double metric = span > 0 ? ((recentCount - 1) * 1000000000.0) / span : toPerSecond(average);

    double averageMs = average / 1000000.0;
    double low1PercentMs = tail.low1Percent / 1000000.0;
    double low01PercentMs = tail.low01Percent / 1000000.0;
    double percentile95Ms = tail.percentile95 / 1000000.0;
    double percentile99Ms = tail.percentile99 / 1000000.0;

    double budgetMs = targetRate > 0 ? 1000.0 / targetRate : 0;

    return Metric{
        metric,
        toPerSecond(tail.low1Percent),
        toPerSecond(tail.low01Percent),
        toPerSecond(tail.percentile95),
        toPerSecond(tail.percentile99),
        averageMs, low1PercentMs, low01PercentMs, percentile95Ms, percentile99Ms,
        percentOf(averageMs, budgetMs),
        percentOf(low1PercentMs, budgetMs),
        percentOf(low01PercentMs, budgetMs),
        percentOf(percentile95Ms, budgetMs),
        percentOf(percentile99Ms, budgetMs)
    };
}

salf::thread::SubMetric
salf::thread::ThreadProfiler::subMetric(int channel, int from, detail::Tail tail) {
    int entryCount = ticks.ends.size();
    if (entryCount == 0) return detail::EMPTY_SUBMETRIC;

    std::vector<int64_t> subsystemTimes = ticks.values[channel];
    std::vector<int64_t> tickTimes = ticks.values[detail::TICK];
    int recentCount = entryCount - from;

    double sum = 0;
    double sumFraction = 0;
    for (int index = from; index < entryCount; index++) {
        int64_t subsystem = subsystemTimes[index];
        sum += subsystem;
        int64_t tick = tickTimes[index];
        if (tick > 0) sumFraction += (double)subsystem / tick;
    }

    double averageMs = recentCount > 0 ? sum / recentCount / 1000000.0 : 0;
    double percentTotal = recentCount > 0 ? (sumFraction / recentCount) * 100.0 : 0;

    return SubMetric{
        averageMs,
        tail.low1Percent / 1000000.0,
        tail.low01Percent / 1000000.0,
        tail.percentile95 / 1000000.0,
        tail.percentile99 / 1000000.0,
        percentTotal
    };
}

salf::thread::detail::Tail salf::thread::ThreadProfiler::computeTail(std::vector<int64_t>& values) {
    size_t count = values.size();
    if (count == 0) return detail::EMPTY_TAIL;
    sortBuffer = values;
    std::sort(sortBuffer.begin(), sortBuffer.end());

    return detail::Tail{
        averageTail(sortBuffer.data(), count, 0.99),
        averageTail(sortBuffer.data(), count, 0.999),
        static_cast<double>(sortBuffer[static_cast<std::size_t>(static_cast<double>(count) * 0.95)]),
        static_cast<double>(sortBuffer[static_cast<std::size_t>(static_cast<double>(count) * 0.99)])
    };
}

void salf::thread::ThreadProfiler::clearHistoryNow() {
    FrameRateData frameData{};
    while (frameQueue.try_dequeue(frameData)) {}
    TickRateData tickData{};
    while (tickQueue.try_dequeue(tickData)) {}
    PollRateData pollData{};
    while (pollQueue.try_dequeue(pollData)) {}

    frames.clear();
    ticks.clear();
    polls.clear();

    hasPrevFrame = false;
    hasPrevTick = false;
    hasPrevPoll = false;
    latestTime = -1;

    frameTail = detail::EMPTY_TAIL;
    frameWorkTail = detail::EMPTY_TAIL;
    pollTail = detail::EMPTY_TAIL;
    pollWorkTail = detail::EMPTY_TAIL;
    tickTails.fill(detail::EMPTY_TAIL);
    hasTails = false;
    lastTailRefresh = 0;

    for (auto& samples : frameStageSamples) samples.clear();
    for (auto& samples : pollStageSamples) samples.clear();
    frameSpikeCount = 0;
    frameSevereSpikeCount = 0;
    worstFrame = 0;
    pollSpikeCount = 0;
    pollSevereSpikeCount = 0;
    worstPoll = 0;
    workEma = 0;

    metrics = {};
    lastLog = detail::getTime();
}

void salf::thread::ThreadProfiler::clearHistory() {
    executor.async([this]() {
        clearHistoryNow();
    });
}

void salf::thread::ThreadProfiler::shutdown() {
    running = false;
    executor.wait_for_all();
}


void salf::thread::ThreadProfiler::setTargetFps(double fps) {
    targetFps = fps;
}

salf::thread::Metrics salf::thread::ThreadProfiler::getMetrics() {
    return metrics;
}

void salf::thread::ThreadProfiler::submitFrameData(const FrameRateData& frameData) {
    frameQueue.enqueue(frameData);
}

void salf::thread::ThreadProfiler::submitTickData(const TickRateData& tickData) {
    tickQueue.enqueue(tickData);
}

void salf::thread::ThreadProfiler::submitPollData(const PollRateData& pollData) {
    pollQueue.enqueue(pollData);
    scheduleCalculationIfDue();
}


salf::thread::ThreadProfiler& salf::thread::ThreadProfiler::getInstance() {
    static ThreadProfiler threadProfiler;
    return threadProfiler;
}

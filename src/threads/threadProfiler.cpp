#include "threadProfiler.h"

#include <algorithm>
#include <cstdint>
#include <cstddef>
#include <atomic>
#include <mutex>
#include <string_view>
#include <vector>
#include <utility>

#include "thread.h"
#include "util/log.h"

namespace {
    using salf::thread::Metric;
    using salf::thread::detail::Tail;

    double toPerSecond(double duration) {
        if (duration <= 0) return 0;
        return 1000000000.0 / duration;
    }

    double percentOf(double valueMs, double budgetMs) {
        return budgetMs > 0 ? (valueMs / budgetMs) * 100.0 : 0;
    }

    void logMetric(std::string_view name, std::string_view rateName, salf::thread::Metric snapshot) {
        salf::util::logInfo(salf::util::LogType::PERFORMANCE,
                            "{}: {:.3f} {} (1% low:{:.3f} 0.1% low:{:.3f} 95th percentile:{:.3f} 99th percentile:{:.3f}) {:.3f} ms (1% low:{:.3f} 0.1% low:{:.3f} 95th percentile:{:.3f} 99th percentile:{:.3f}) {:.3f}% of budget (1% low:{:.3f}% 0.1% low:{:.3f}% 95th percentile:{:.3f}% 99th percentile:{:.3f}%)",
                            name, snapshot.metric, rateName, snapshot.metric1, snapshot.metric01, snapshot.metric95,
                            snapshot.metric99, snapshot.metricTime, snapshot.metricTime1, snapshot.metricTime01,
                            snapshot.metricTime95, snapshot.metricTime99, snapshot.percentBudget,
                            snapshot.percentBudget1, snapshot.percentBudget01, snapshot.percentBudget95,
                            snapshot.percentBudget99);
    }

    double averageTail(const std::vector<int64_t>& sorted, double percentileCutoff) {
        const size_t count = sorted.size();
        const int startIndex = std::min<double>((count * percentileCutoff), count - 1);
        int64_t sum = 0;
        for (size_t index = startIndex; index < count; index++) {
            sum += sorted[index];
        }
        return static_cast<double>(sum) / (count - startIndex);
    }

    Tail computeTail(const std::vector<int64_t>& values, std::vector<int64_t>& sortBuffer) {
        const size_t count = values.size();
        if (count == 0) return {};
        sortBuffer = values;
        std::sort(sortBuffer.begin(), sortBuffer.end());

        return Tail{
            averageTail(sortBuffer, 0.99), averageTail(sortBuffer, 0.999),
            static_cast<double>(sortBuffer[static_cast<size_t>(static_cast<double>(count) * 0.95)]),
            static_cast<double>(sortBuffer[static_cast<size_t>(static_cast<double>(count) * 0.99)])
        };
    }

    void logEventMetric(std::string_view name, const std::vector<int64_t>& times, const Metric& snapshot) {
        if (times.empty()) return;
        logInfo(salf::util::LogType::PERFORMANCE,
                "{}: {:.0f} events in last second, last {:.3f} ms, avg {:.3f} ms, max {:.3f} ms", name, snapshot.metric,
                times.back() / 1e6, snapshot.metricTime, *std::max_element(times.begin(), times.end()) / 1e6);
    }

    Metric summarize(const std::vector<int64_t>& ends, const std::vector<int64_t>& values, size_t from,
                     double targetRate, const Tail& tail) {
        const size_t entryCount = ends.size();
        if (entryCount == 0) return {};

        const size_t recentCount = entryCount - from;

        double average = 0;
        for (size_t index = from; index < entryCount; index++) {
            average += values[index];
        }
        if (recentCount > 0) average /= recentCount;

        const int64_t span = recentCount > 1 ? ends[entryCount - 1] - ends[from] : 0;
        const double rate = span > 0 ? ((recentCount - 1) * 1000000000.0) / span : toPerSecond(average);

        const double averageMs = average / 1000000.0;
        const double low1PercentMs = tail.low1Percent / 1000000.0;
        const double low01PercentMs = tail.low01Percent / 1000000.0;
        const double percentile95Ms = tail.percentile95 / 1000000.0;
        const double percentile99Ms = tail.percentile99 / 1000000.0;

        const double budgetMs = targetRate > 0 ? 1000.0 / targetRate : 0;

        return Metric{
            rate, toPerSecond(tail.low1Percent), toPerSecond(tail.low01Percent), toPerSecond(tail.percentile95),
            toPerSecond(tail.percentile99), averageMs, low1PercentMs, low01PercentMs, percentile95Ms, percentile99Ms,
            percentOf(averageMs, budgetMs), percentOf(low1PercentMs, budgetMs), percentOf(low01PercentMs, budgetMs),
            percentOf(percentile95Ms, budgetMs), percentOf(percentile99Ms, budgetMs)
        };
    }
}

void salf::thread::detail::Series::add(int64_t end, int64_t interval, int64_t work) {
    ends.push_back(end);
    intervals.push_back(interval);
    works.push_back(work);
}

void salf::thread::detail::Series::evict(int64_t referenceTime, int64_t maxAge) {
    const size_t entryCount = ends.size();
    size_t evictCount = 0;
    while (evictCount < entryCount) {
        const int64_t age = referenceTime - ends[evictCount];
        const bool tooOld = age > maxAge;
        const bool overflow = entryCount - evictCount > MAX_ENTRIES && age > SOFT_AGE_CAP_NS;
        if (!tooOld && !overflow) break;
        evictCount++;
    }
    if (evictCount == 0) return;
    for (auto* values : {&ends, &intervals, &works}) {
        values->erase(values->begin(), values->begin() + evictCount);
    }
}

size_t salf::thread::detail::Series::recentStart(int64_t referenceTime) const {
    size_t index = ends.size();
    while (index > 0 && referenceTime - ends[index - 1] <= ONE_SECOND_NS) {
        index--;
    }
    return index;
}

void salf::thread::detail::Series::clear() {
    ends.clear();
    intervals.clear();
    works.clear();
}

salf::thread::detail::Channel::Channel(ChannelConfig config)
    : config(std::move(config)), targetRate(this->config.targetRate), stageSamples(this->config.stageNames.size()),
      stageFractionSums(this->config.stageNames.size()) {}

void salf::thread::detail::Channel::drain(int64_t& latestTime) {
    Sample sample{};
    while (queue.try_dequeue(sample)) {
        record(sample);
        latestTime = std::max(latestTime, sample.end);
    }
}

void salf::thread::detail::Channel::record(const Sample& sample) {
    const int64_t work = sample.end - sample.start;
    for (size_t i = 0; i < stageSamples.size(); i++) {
        stageSamples[i].push_back(sample.stages[i]);
        if (work > 0) stageFractionSums[i] += static_cast<double>(sample.stages[i]) / work;
    }
    if (config.trackSpikes) countSpike(work);

    if (config.eventDriven) series.add(sample.end, 0, work);
    else if (hasPrev) series.add(sample.end, sample.start - prevStart, work);
    prevStart = sample.start;
    hasPrev = true;
}

void salf::thread::detail::Channel::countSpike(int64_t work) {
    worst = std::max(worst, work);

    const double rate = targetRate.load(std::memory_order_relaxed);
    const bool capped = rate > 0;
    const double ref = capped ? 1000000000.0 / rate : workEma;
    const double minorMult = capped ? 1.0 : 2.0;
    const double severeMult = capped ? 2.0 : 4.0;
    if (ref > 0) {
        if (work > ref * severeMult) severeSpikeCount++;
        else if (work > ref * minorMult) spikeCount++;
    }
    workEma = workEma == 0 ? work : workEma * 0.98 + work * 0.02;
}

void salf::thread::detail::Channel::refreshTails() {
    intervalTail = computeTail(series.intervals, sortBuffer);
    workTail = computeTail(series.works, sortBuffer);
}

void salf::thread::detail::Channel::computeMetric(int64_t referenceTime, Metrics& out) const {
    const size_t from = series.recentStart(referenceTime);

    if (config.eventDriven) {
        Metric result = summarize(series.ends, series.works, 0, 0, workTail);
        result.metric = static_cast<double>(series.ends.size() - from);
        result.metric1 = result.metric01 = result.metric95 = result.metric99 = 0;
        out.*config.output = result;
        return;
    }

    const double target = targetRate.load(std::memory_order_relaxed);
    const Metric pacing = summarize(series.ends, series.intervals, from, target, intervalTail);
    Metric result = summarize(series.ends, series.works, from, target, workTail);

    result.metric = pacing.metric;
    result.metric1 = pacing.metric1;
    result.metric01 = pacing.metric01;
    result.metric95 = pacing.metric95;
    result.metric99 = pacing.metric99;

    out.*config.output = result;
}

void salf::thread::detail::Channel::logSummary(const Metrics& metrics) const {
    if (config.eventDriven) logEventMetric(config.name, series.works, metrics.*config.output);
    else logMetric(config.name, config.rateName, metrics.*config.output);
}

void salf::thread::detail::Channel::logStagesAndReset() {
    for (size_t i = 0; i < stageSamples.size(); i++) {
        auto& samples = stageSamples[i];
        const double fractionSum = stageFractionSums[i];
        stageFractionSums[i] = 0;
        if (samples.empty()) continue;
        std::sort(samples.begin(), samples.end());
        if (samples.back() == 0) {
            samples.clear();
            continue;
        }
        double sum = 0;
        for (int64_t sample : samples) sum += sample;
        logInfo(util::LogType::PERFORMANCE, "{}: avg {:.3f} ms ({:.3f}% of {}) p99 {:.3f} ms max {:.3f} ms",
                config.stageNames[i], sum / samples.size() / 1e6, fractionSum / samples.size() * 100.0, config.name,
                samples[static_cast<size_t>(samples.size() * 0.99)] / 1e6, samples.back() / 1e6);
        samples.clear();
    }

    if (!config.trackSpikes) return;
    logInfo(util::LogType::PERFORMANCE, "{} Spikes: {} minor, {} severe, worst frame {:.3f} ms", config.name,
            spikeCount, severeSpikeCount, worst / 1e6);
    resetSpikes();
}

void salf::thread::detail::Channel::resetSpikes() {
    spikeCount = 0;
    severeSpikeCount = 0;
    worst = 0;
}

void salf::thread::detail::Channel::clear() {
    Sample discarded{};
    while (queue.try_dequeue(discarded)) {}

    series.clear();
    hasPrev = false;
    intervalTail = {};
    workTail = {};
    for (auto& samples : stageSamples) samples.clear();
    std::fill(stageFractionSums.begin(), stageFractionSums.end(), 0.0);
    resetSpikes();
    workEma = 0;
}


salf::thread::ThreadProfiler::ThreadProfiler() {
    lastLog = detail::getTime();
    lastSchedule.store(lastLog, std::memory_order_relaxed);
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
    if (detail::getTime() - lastLog <= detail::LOG_INTERVAL_NS) return;
    lastLog = detail::getTime();

    const Metrics snapshot = metrics;
    for (const auto& channel : channels) channel.logSummary(snapshot);
    for (auto& channel : channels) channel.logStagesAndReset();
}

void salf::thread::ThreadProfiler::calculate() {
    for (auto& channel : channels) channel.drain(latestTime);
    if (latestTime == -1) return;
    const int64_t referenceTime = latestTime;

    for (auto& channel : channels) channel.evict(referenceTime);

    if (!hasTails || referenceTime - lastTailRefresh >= detail::TAIL_INTERVAL_NS) {
        for (auto& channel : channels) channel.refreshTails();
        lastTailRefresh = referenceTime;
        hasTails = true;
    }

    Metrics result{};
    for (const auto& channel : channels) channel.computeMetric(referenceTime, result);
    publishMetrics(result);
}

void salf::thread::ThreadProfiler::publishMetrics(const Metrics& next) {
    std::lock_guard lock(metricsMutex);
    metrics = next;
}

void salf::thread::ThreadProfiler::clearHistoryNow() {
    for (auto& channel : channels) channel.clear();

    latestTime = -1;
    hasTails = false;
    lastTailRefresh = 0;
    publishMetrics({});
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
    channels[detail::FRAME_CHANNEL].setTargetRate(fps);
}

salf::thread::Metrics salf::thread::ThreadProfiler::getMetrics() {
    std::lock_guard lock(metricsMutex);
    return metrics;
}

void salf::thread::ThreadProfiler::submitFrameData(const FrameRateData& frameData) {
    channels[detail::FRAME_CHANNEL].submit(makeSample(frameData, frameData.frameStart, frameData.frameEnd,
                                                      detail::FRAME_STAGES));
    scheduleCalculationIfDue();
}

void salf::thread::ThreadProfiler::submitTickData(const TickRateData& tickData) {
    channels[detail::TICK_CHANNEL].submit(makeSample(tickData, tickData.tickStart, tickData.tickEnd,
                                                     detail::TICK_STAGES));
    scheduleCalculationIfDue();
}

void salf::thread::ThreadProfiler::submitPollData(const PollRateData& pollData) {
    channels[detail::POLL_CHANNEL].submit(makeSample(pollData, pollData.pollStart, pollData.pollEnd,
                                                     detail::POLL_STAGES));
    scheduleCalculationIfDue();
}

void salf::thread::ThreadProfiler::submitUIData(const UIRateData& uiData) {
    channels[detail::UI_CHANNEL].submit(makeSample(uiData, uiData.uiStart, uiData.uiEnd, detail::UI_STAGES));
    scheduleCalculationIfDue();
}

salf::thread::ThreadProfiler& salf::thread::ThreadProfiler::getInstance() {
    static ThreadProfiler threadProfiler;
    return threadProfiler;
}

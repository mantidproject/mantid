// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2026 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#include "MantidDataHandling/EventFill.h"

#include "tbb/blocked_range.h"
#include "tbb/global_control.h"
#include "tbb/parallel_reduce.h"

#include <algorithm>
#include <functional>
#include <numeric>

namespace Mantid::DataHandling::EventFill {

namespace {
/// Events each split of countEventsPerDetId counts: large grains keep the number of splits, each with its own counts,
/// small
constexpr size_t GRAINSIZE{1 << 20};

/// Events in each range that fillInPlace fills in parallel, so banks with fewer events are filled in one range
constexpr size_t EVENTS_PER_FILL_RANGE{size_t(1) << 24};

/** EventsPerDetIdCounter
 * A functor for use with tbb::parallel_reduce, which counts the events on each detector ID in [minId, maxId] over a
 * subrange of the event ids. Each split counts into its own vector, and these are then added together.
 */
class EventsPerDetIdCounter {
  std::span<const uint32_t> m_detIds;
  uint32_t m_minId;
  uint32_t m_maxId;

public:
  std::vector<size_t> counts;

  EventsPerDetIdCounter(std::span<const uint32_t> detIds, const uint32_t minId, const uint32_t maxId)
      : m_detIds(detIds), m_minId(minId), m_maxId(maxId), counts(static_cast<size_t>(maxId - minId) + 1, 0) {}

  // start the split with its own empty counts
  EventsPerDetIdCounter(EventsPerDetIdCounter &other, tbb::split)
      : m_detIds(other.m_detIds), m_minId(other.m_minId), m_maxId(other.m_maxId), counts(other.counts.size(), 0) {}

  void operator()(tbb::blocked_range<size_t> const &range) {
    for (size_t i = range.begin(); i < range.end(); ++i) {
      const auto detId = m_detIds[i];
      if (detId >= m_minId && detId <= m_maxId)
        ++counts[detId - m_minId];
    }
  }

  void join(EventsPerDetIdCounter const &other) {
    std::transform(counts.cbegin(), counts.cend(), other.counts.cbegin(), counts.begin(), std::plus<size_t>());
  }
};
} // namespace

std::vector<size_t> countEventsPerDetId(std::span<const uint32_t> detIds, const size_t numEvents, const uint32_t minId,
                                        const uint32_t maxId) {
  EventsPerDetIdCounter counter(detIds, minId, maxId);
  tbb::parallel_reduce(tbb::blocked_range<size_t>(0, std::min(numEvents, detIds.size()), GRAINSIZE), counter);
  return std::move(counter.counts);
}

uint32_t balancedMidId(std::vector<size_t> const &counts, const uint32_t minId) {
  const size_t total = std::accumulate(counts.cbegin(), counts.cend(), static_cast<size_t>(0));
  const size_t half = (total + 1) / 2;
  size_t cumulative = 0;
  for (size_t i = 0; i < counts.size(); ++i) {
    cumulative += counts[i];
    if (cumulative >= half)
      return minId + static_cast<uint32_t>(i);
  }
  return minId + static_cast<uint32_t>(counts.size() - 1);
}

size_t numFillRanges(const size_t numEvents, const size_t numDetIds) {
  const size_t byEvents = (numEvents + EVENTS_PER_FILL_RANGE - 1) / EVENTS_PER_FILL_RANGE;
  const size_t byCores = tbb::global_control::active_value(tbb::global_control::max_allowed_parallelism);
  const size_t byMemory = numEvents / std::max<size_t>(numDetIds, 1);
  return std::max<size_t>(1, std::min({byEvents, byCores, byMemory}));
}

PulseRanges::PulseRanges(const PulseIndexer &indexer, const size_t numRanges) : m_rangeStart(numRanges + 1, 0) {
  size_t eventsInPulses = 0;
  for (const auto &pulse : indexer) {
    if (pulse.eventIndexStop > pulse.eventIndexStart) {
      m_pulses.push_back(pulse);
      eventsInPulses += pulse.eventIndexStop - pulse.eventIndexStart;
    }
  }
  std::fill(m_rangeStart.begin() + 1, m_rangeStart.end(), m_pulses.size());
  size_t eventsSoFar = 0;
  size_t range = 1;
  for (size_t k = 0; k < m_pulses.size() && range < numRanges; ++k) {
    eventsSoFar += m_pulses[k].eventIndexStop - m_pulses[k].eventIndexStart;
    while (range < numRanges && eventsSoFar * numRanges >= eventsInPulses * range)
      m_rangeStart[range++] = k + 1;
  }
}

bool listsAreShared(const EventLists &lists, const uint32_t minId, std::vector<size_t> const &totals) {
  std::vector<const void *> used;
  for (size_t i = 0; i < totals.size(); ++i) {
    if (totals[i] > 0)
      used.emplace_back(lists[minId + i]);
  }
  std::sort(used.begin(), used.end());
  return std::adjacent_find(used.cbegin(), used.cend()) != used.cend();
}

std::vector<std::vector<Types::Event::TofEvent *>> growLists(const EventLists &lists, const uint32_t minId,
                                                             std::vector<size_t> const &totals,
                                                             std::vector<std::vector<size_t>> const &rangeCounts) {
  std::vector<std::vector<Types::Event::TofEvent *>> rangeCursors(
      rangeCounts.size(), std::vector<Types::Event::TofEvent *>(totals.size(), nullptr));
  tbb::parallel_for(size_t(0), totals.size(), [&](const size_t i) {
    if (totals[i] == 0)
      return;
    auto *list = lists[minId + i];
    const size_t existing = list->size();
    list->resize(existing + totals[i]);
    auto *position = list->data() + existing;
    for (size_t range = 0; range < rangeCounts.size(); ++range) {
      rangeCursors[range][i] = position;
      position += rangeCounts[range][i];
    }
  });
  return rangeCursors;
}

} // namespace Mantid::DataHandling::EventFill

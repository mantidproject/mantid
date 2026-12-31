// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2026 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once

#include "MantidDataHandling/BankPulseTimes.h"
#include "MantidDataHandling/DefaultEventLoader.h"
#include "MantidDataHandling/PulseIndexer.h"
#include "MantidTypes/Event/TofEvent.h"

#include "tbb/parallel_for.h"

#include <cstdint>
#include <span>
#include <vector>

/** Helpers that LoadBankFromDiskTask uses to count a bank's events per detector ID and to fill the event lists in
 * place, in parallel ranges of events.
 */
namespace Mantid::DataHandling::EventFill {

/** Count the events on each detector ID in [minId, maxId], using the first numEvents entries of detIds
 * @return the counts, where index 0 is minId
 */
std::vector<size_t> countEventsPerDetId(std::span<const uint32_t> detIds, const size_t numEvents, const uint32_t minId,
                                        const uint32_t maxId);

/** Find the detector ID to split [minId, maxId] at so each side has about half the events
 * @param counts :: events per detector ID, where index 0 is minId
 * @param minId :: first detector ID in counts
 * @return the last detector ID of the first half
 */
uint32_t balancedMidId(std::vector<size_t> const &counts, const uint32_t minId);

/** How many contiguous ranges of events to fill a bank in, in parallel: one per EVENTS_PER_FILL_RANGE events, but no
 * more than the cores TBB may use (which follows MultiThreaded.MaxCores), and no more than numEvents / numDetIds. Each
 * range keeps a count and a write position for every detector ID, so the last limit keeps those smaller than the
 * events the range writes.
 * @param numEvents :: events in the bank
 * @param numDetIds :: detector IDs the bank's events are filled into
 */
size_t numFillRanges(const size_t numEvents, const size_t numDetIds);

/** The pulses with events in a bank's arrays, split into contiguous ranges holding about the same number of events.
 *
 * A PulseIndexer over part of the arrays does not find the right pulses, so the split is made between the pulses of
 * one PulseIndexer over all of them.
 */
class PulseRanges {
public:
  PulseRanges(const PulseIndexer &indexer, const size_t numRanges);

  size_t size() const { return m_rangeStart.size() - 1; }

  /** Call func(arrayIndex, pulseTime) for each event in one range, in order. The inner loop is only over the current
   * pulse's own events, so each event is visited once and the time is linear in the range's events.
   */
  template <typename Func> void forEachEvent(const size_t range, const BankPulseTimes &pulseTimes, Func &&func) const {
    for (size_t k = m_rangeStart[range]; k < m_rangeStart[range + 1]; ++k) {
      const auto &pulse = m_pulses[k];
      const auto &pulseTime = pulseTimes.pulseTime(pulse.pulseIndex);
      for (size_t i = pulse.eventIndexStart; i < pulse.eventIndexStop; ++i)
        func(i, pulseTime);
    }
  }

private:
  std::vector<PulseIndexer::IteratorValue> m_pulses;
  /// range r has pulses [m_rangeStart[r], m_rangeStart[r + 1])
  std::vector<size_t> m_rangeStart;
};

using EventLists = std::vector<std::vector<Types::Event::TofEvent> *>;

/** Count each range's events for each list, in parallel
 *
 * The ranges do not overlap, so each event is visited once: the total work is O(events + ranges * width), where the
 * second term is zeroing the counts. When there is more than one range, numFillRanges keeps that term no larger than
 * the number of events.
 * @param ranges :: the ranges of pulses to count
 * @param pulseTimes :: the bank's pulse times
 * @param ids :: the detector ID of each event
 * @param tofs :: the time-of-flight of each event, matching ids
 * @param isKept :: isKept(id, tof) is whether the filters keep an event with an ID in [minId, minId + width)
 * @param lists :: the event list for each detector ID, null for IDs with no list
 * @param minId :: the first detector ID counted
 * @param width :: how many detector IDs are counted, from minId
 * @return counts[range][id - minId]
 */
template <typename IsKept>
std::vector<std::vector<size_t>> countEventsPerRange(const PulseRanges &ranges, const BankPulseTimes &pulseTimes,
                                                     std::span<const uint32_t> ids, std::span<const float> tofs,
                                                     const IsKept &isKept, const EventLists &lists,
                                                     const uint32_t minId, const size_t width) {
  std::vector<std::vector<size_t>> rangeCounts(ranges.size(), std::vector<size_t>(width, 0));
  tbb::parallel_for(size_t(0), ranges.size(), [&](const size_t range) {
    auto &counts = rangeCounts[range];
    ranges.forEachEvent(range, pulseTimes, [&](const size_t i, const auto &) {
      const uint32_t id = ids[i];
      if (isKept(id, static_cast<double>(tofs[i])) && lists[id])
        ++counts[id - minId];
    });
  });
  return rangeCounts;
}

/// Whether two detector IDs with events, where index 0 of totals is minId, share one list
bool listsAreShared(const EventLists &lists, const uint32_t minId, std::vector<size_t> const &totals);

/** Grow each list once to fit its new events, in parallel, and give every range its start in each list, after any
 * events already there and the earlier ranges' events
 * @return cursors[range][id - minId], null for detector IDs with no events
 */
std::vector<std::vector<Types::Event::TofEvent *>> growLists(const EventLists &lists, const uint32_t minId,
                                                             std::vector<size_t> const &totals,
                                                             std::vector<std::vector<size_t>> const &rangeCounts);

/** Write each range's events from its own start in every list, in parallel
 *
 * The ranges do not overlap, so each event is visited once and written in constant time: the total work is O(events).
 * @return the time-of-flight limits and counts of all the ranges
 */
template <typename IsKept>
TofStats fillRanges(const PulseRanges &ranges, const BankPulseTimes &pulseTimes, std::span<const uint32_t> ids,
                    std::span<const float> tofs, const IsKept &isKept, const uint32_t minId,
                    std::vector<std::vector<Types::Event::TofEvent *>> &rangeCursors) {
  std::vector<TofStats> stats(ranges.size());
  tbb::parallel_for(size_t(0), ranges.size(), [&](const size_t range) {
    auto &cursors = rangeCursors[range];
    auto &stat = stats[range];
    ranges.forEachEvent(range, pulseTimes, [&](const size_t i, const auto &pulseTime) {
      const uint32_t id = ids[i];
      const auto tof = static_cast<double>(tofs[i]);
      if (!isKept(id, tof))
        return;
      auto *&cursor = cursors[id - minId];
      if (cursor) {
        *cursor = Types::Event::TofEvent(tof, pulseTime);
        ++cursor;
      } else {
        ++stat.discardedEvents;
      }
      stat.add(tof);
    });
  });
  TofStats total;
  for (const auto &stat : stats)
    total.merge(stat);
  return total;
}

} // namespace Mantid::DataHandling::EventFill

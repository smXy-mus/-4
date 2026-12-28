#pragma once

#include "nexus/piano_roll_model.hpp"
#include "nexus/playlist_model.hpp"
#include "nexus/transport_clock.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

namespace nexus {

// Converts Playlist pattern clips + Piano Roll notes into bounded sample-offset
// events. It is a scheduler only: a future voice renderer consumes these events.
class PatternScheduler final {
public:
    static constexpr std::size_t kMaxFrames = 256;
    static constexpr std::size_t kEventCapacity = 2048;
    static constexpr std::uint64_t kTicksPerBar = 4u * TransportClock::kPpq;
    static constexpr std::uint64_t kTicksPerStep = TransportClock::kPpq / 4u;

    enum class EventType : std::uint8_t { note_off, note_on };

    struct Event {
        std::uint16_t frame_offset = 0;
        EventType type = EventType::note_off;
        std::uint8_t track = 0;
        std::uint8_t pitch = 0;
        std::uint8_t velocity = 0;
        std::uint32_t clip_id = 0;
        std::uint32_t note_id = 0;
    };

    struct EventBuffer {
        std::array<Event, kEventCapacity> events{};
        std::size_t count = 0;
        bool overflow = false;

        void clear() noexcept { count = 0; overflow = false; }
    };

    // Pattern clip kind is 1 in PlaylistModel. Notes are relative to the
    // pattern start; one Piano Roll step is a sixteenth note (240 PPQ ticks).
    // Events at exactly the block end are deferred to the next block.
    static bool collect(const PlaylistModel& playlist,
                        const PianoRollModel& piano_roll,
                        const TransportClock& clock,
                        std::size_t frame_count,
                        EventBuffer& output,
                        bool restore_active_notes = true) noexcept {
        output.clear();
        if (frame_count == 0 || frame_count > kMaxFrames) return false;
        if (!clock.running()) return true;

        const std::uint64_t block_start = clock.position_ticks();
        const std::uint64_t block_end_sample = frame_count;

        for (std::size_t clip_index = 0; clip_index < PlaylistModel::kCapacity; ++clip_index) {
            const PlaylistModel::Clip* clip = playlist.at(clip_index);
            if (clip == nullptr || clip->kind != 1 || clip->muted) continue;

            const std::uint64_t clip_start =
                static_cast<std::uint64_t>(clip->start) * kTicksPerBar;
            const std::uint64_t clip_end =
                (static_cast<std::uint64_t>(clip->start) + clip->length) * kTicksPerBar;

            for (std::size_t note_index = 0; note_index < PianoRollModel::kCapacity; ++note_index) {
                const PianoRollModel::Note* note = piano_roll.at(note_index);
                if (note == nullptr) continue;

                const std::uint64_t note_start =
                    clip_start + static_cast<std::uint64_t>(note->start) * kTicksPerStep;
                if (note_start >= clip_end) continue;
                const std::uint64_t raw_note_end =
                    note_start + static_cast<std::uint64_t>(note->length) * kTicksPerStep;
                const std::uint64_t note_end = std::min(raw_note_end, clip_end);
                if (note_end < block_start) continue;

                // If playback begins in the middle of a note, restore its
                // active state at sample zero before scheduling its note-off.
                if (note_start < block_start && note_end > block_start) {
                    if (restore_active_notes &&
                        !append(output, Event{0, EventType::note_on, clip->track,
                                              note->pitch, note->velocity,
                                              clip->id, note->id})) return false;
                } else if (note_start > block_start ||
                           (note_start == block_start &&
                            (restore_active_notes || clock.phase_numerator() == 0))) {
                    const std::uint64_t on_offset = clock.samples_until_tick(note_start);
                    if (on_offset < block_end_sample) {
                        if (!append(output, Event{static_cast<std::uint16_t>(on_offset),
                                                   EventType::note_on, clip->track,
                                                   note->pitch, note->velocity,
                                                   clip->id, note->id})) return false;
                    }
                }

                const std::uint64_t off_offset = clock.samples_until_tick(note_end);
                if (off_offset < block_end_sample) {
                    if (!append(output, Event{static_cast<std::uint16_t>(off_offset),
                                               EventType::note_off, clip->track,
                                               note->pitch, 0, clip->id, note->id})) return false;
                }
            }
        }

        std::sort(output.events.begin(), output.events.begin() +
                  static_cast<std::ptrdiff_t>(output.count),
                  [](const Event& a, const Event& b) noexcept {
                      if (a.frame_offset != b.frame_offset)
                          return a.frame_offset < b.frame_offset;
                      if (a.type != b.type)
                          return a.type == EventType::note_off;
                      if (a.track != b.track) return a.track < b.track;
                      if (a.pitch != b.pitch) return a.pitch < b.pitch;
                      if (a.clip_id != b.clip_id) return a.clip_id < b.clip_id;
                      return a.note_id < b.note_id;
                  });
        return true;
    }

private:
    static bool append(EventBuffer& output, const Event& event) noexcept {
        if (output.count >= output.events.size()) {
            output.overflow = true;
            return false;
        }
        output.events[output.count++] = event;
        return true;
    }
};

} // namespace nexus

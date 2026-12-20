#pragma once

#include <QString>

// Events that can have a custom sound effect.
enum class SoundEvent {
	StreamingStarted = 0,
	StreamingStopped,
	RecordingStarted,
	RecordingStopped,
	ReplayStarted,
	ReplayStopped,
	ReplaySaved,
	Muted,
	Unmuted,
	Count
};

constexpr int kSoundEventCount = (int)SoundEvent::Count;

const char *soundEventKey(SoundEvent e);   // config key suffix, e.g. "replay_saved"
const char *soundEventLabel(SoundEvent e); // UI label, e.g. "Replay saved"

// Plays an audio file asynchronously (a new sound interrupts the previous one).
// Windows: .wav / .mp3 / .wma. Other platforms: no-op. Empty or missing paths are ignored.
void playSoundFile(const QString &path);

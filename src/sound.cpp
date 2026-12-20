#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#endif

#include "sound.hpp"

#include <QDir>
#include <QFileInfo>

#ifdef _WIN32
#include <windows.h>
#include <mmsystem.h>
#ifdef _MSC_VER
#pragma comment(lib, "winmm.lib")
#endif
#endif

const char *soundEventKey(SoundEvent e)
{
	switch (e) {
	case SoundEvent::StreamingStarted: return "streaming_started";
	case SoundEvent::StreamingStopped: return "streaming_stopped";
	case SoundEvent::RecordingStarted: return "recording_started";
	case SoundEvent::RecordingStopped: return "recording_stopped";
	case SoundEvent::ReplayStarted: return "replay_started";
	case SoundEvent::ReplayStopped: return "replay_stopped";
	case SoundEvent::ReplaySaved: return "replay_saved";
	case SoundEvent::Muted: return "muted";
	case SoundEvent::Unmuted: return "unmuted";
	default: return "unknown";
	}
}

const char *soundEventLabel(SoundEvent e)
{
	switch (e) {
	case SoundEvent::StreamingStarted: return "Streaming started";
	case SoundEvent::StreamingStopped: return "Streaming stopped";
	case SoundEvent::RecordingStarted: return "Recording started";
	case SoundEvent::RecordingStopped: return "Recording stopped";
	case SoundEvent::ReplayStarted: return "Replay buffer started";
	case SoundEvent::ReplayStopped: return "Replay buffer stopped";
	case SoundEvent::ReplaySaved: return "Replay saved";
	case SoundEvent::Muted: return "Audio / mic muted";
	case SoundEvent::Unmuted: return "Audio / mic unmuted";
	default: return "";
	}
}

void playSoundFile(const QString &path)
{
	if (path.isEmpty() || !QFileInfo::exists(path))
		return;

#ifdef _WIN32
	const QString native = QDir::toNativeSeparators(path);
	const QString ext = QFileInfo(path).suffix().toLower();

	if (ext == "wav") {
		PlaySoundW((LPCWSTR)native.utf16(), nullptr, SND_FILENAME | SND_ASYNC | SND_NODEFAULT);
		return;
	}

	// mp3 / wma etc. through MCI, with one reusable alias so a new sound replaces the old one.
	const QString open = QString("open \"%1\" alias obsstatusoverlay").arg(native);
	mciSendStringW(L"close obsstatusoverlay", nullptr, 0, nullptr);
	if (mciSendStringW((LPCWSTR)open.utf16(), nullptr, 0, nullptr) == 0)
		mciSendStringW(L"play obsstatusoverlay", nullptr, 0, nullptr);
#endif
}

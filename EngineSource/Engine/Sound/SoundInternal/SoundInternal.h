#pragma once
#include <AL/al.h>
#include <AL/alc.h>
#include <AL/efx.h>
#include <atomic>

namespace engine::sound
{
	struct SoundEffectCache;

	struct SoundContext_Private
	{
		ALCcontext* Context = nullptr;

		ALuint Effects = 0;
	};

	struct SoundDevice_Private
	{
		ALCdevice* Device = nullptr;

		LPALGENFILTERS alGenFilters = nullptr;
		LPALDELETEFILTERS alDeleteFilters = nullptr;
		LPALISFILTER alIsFilter = nullptr;
		LPALFILTERI alFilteri = nullptr;
		LPALFILTERIV alFilteriv = nullptr;
		LPALFILTERF alFilterf = nullptr;
		LPALFILTERFV alFilterfv = nullptr;
		LPALGETFILTERI alGetFilteri = nullptr;
		LPALGETFILTERIV alGetFilteriv = nullptr;
		LPALGETFILTERF alGetFilterf = nullptr;
		LPALGETFILTERFV alGetFilterfv = nullptr;

		LPALGENEFFECTS alGenEffects = nullptr;
		LPALDELETEEFFECTS alDeleteEffects = nullptr;
		LPALISEFFECT alIsEffect = nullptr;
		LPALEFFECTI alEffecti = nullptr;
		LPALEFFECTIV alEffectiv = nullptr;
		LPALEFFECTF alEffectf = nullptr;
		LPALEFFECTFV alEffectfv = nullptr;
		LPALGETEFFECTI alGetEffecti = nullptr;
		LPALGETEFFECTIV alGetEffectiv = nullptr;
		LPALGETEFFECTF alGetEffectf = nullptr;
		LPALGETEFFECTFV alGetEffectfv = nullptr;

		LPALGENAUXILIARYEFFECTSLOTS alGenAuxiliaryEffectSlots = nullptr;
		LPALDELETEAUXILIARYEFFECTSLOTS alDeleteAuxiliaryEffectSlots = nullptr;
		LPALISAUXILIARYEFFECTSLOT alIsAuxiliaryEffectSlot = nullptr;
		LPALAUXILIARYEFFECTSLOTI alAuxiliaryEffectSloti = nullptr;
		LPALAUXILIARYEFFECTSLOTIV alAuxiliaryEffectSlotiv = nullptr;
		LPALAUXILIARYEFFECTSLOTF alAuxiliaryEffectSlotf = nullptr;
		LPALAUXILIARYEFFECTSLOTFV alAuxiliaryEffectSlotfv = nullptr;
		LPALGETAUXILIARYEFFECTSLOTI alGetAuxiliaryEffectSloti = nullptr;
		LPALGETAUXILIARYEFFECTSLOTIV alGetAuxiliaryEffectSlotiv = nullptr;
		LPALGETAUXILIARYEFFECTSLOTF alGetAuxiliaryEffectSlotf = nullptr;
		LPALGETAUXILIARYEFFECTSLOTFV alGetAuxiliaryEffectSlotfv = nullptr;
	};

	struct ReverbVolume_Private
	{
		ALuint ALEffectSlot = 0;
	};

	struct SoundBuffer
	{
		ALuint ALBuffer = 0;
		std::string FilePath;
		std::atomic<size_t> References = 1;
	};

	struct SoundSource
	{
		ALuint ALSource = 0;
		SoundEffectCache* CacheRef = nullptr;
		bool Is3D = true;
	};
}

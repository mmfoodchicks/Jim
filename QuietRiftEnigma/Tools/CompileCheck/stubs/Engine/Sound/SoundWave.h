#pragma once
#include "CoreMinimal.h"
#include "HAL/ThreadSafeCounter.h"
#include "Misc/Guid.h"
#include "UObject/ObjectMacros.h"
#include "StubAssetTypes.h"
#include "PerPlatformProperties.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundGroups.h"
#include "Sound/SoundWaveLoadingBehavior.h"
#include "AudioForwards_Stub.h"
class ITargetPlatform; class UAssetImportData; class UCurveTable; class UWaveformTransformationBase; struct FSubtitleCue; struct FPlatformAudioCookOverrides; struct FWaveInstance; class FAsyncAudioDecompress;
enum EDecompressionType : int { DTYPE_Setup, DTYPE_Invalid, DTYPE_RealTime, DTYPE_Procedural, DTYPE_Xenon, DTYPE_Streaming, DTYPE_MAX };
enum class ESoundAssetCompressionType : uint8 { BinkAudio, ADPCM, PCM, Opus, PlatformSpecific, ProjectDefined, RADAudio };
enum class ESoundWavePrecacheState { NotStarted, InProgress, Done };
struct FSoundWaveSpectralData { UE_STUB_STRUCT(FSoundWaveSpectralData) UPROPERTY() float FrequencyHz; UPROPERTY() float Magnitude; UPROPERTY() float NormalizedMagnitude; FSoundWaveSpectralData(); };
struct FSoundWaveEnvelopeTimeData { UE_STUB_STRUCT(FSoundWaveEnvelopeTimeData) UPROPERTY() float Amplitude; UPROPERTY() float TimeSec; FSoundWaveEnvelopeTimeData(); };
struct FSoundWaveCuePoint { UE_STUB_STRUCT(FSoundWaveCuePoint) UPROPERTY() int32 CuePointID; UPROPERTY() FString Label; UPROPERTY() int32 FramePosition; UPROPERTY() int32 FrameLength; bool IsLoopRegion() const; };
class USoundWave : public USoundBase
{
	UE_STUB_CLASS(USoundWave, USoundBase)
	USoundWave(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); virtual ~USoundWave();
	UPROPERTY() TObjectPtr<class UAssetImportData> AssetImportData; TMap<FName, uint32> AsyncLoadingDataFormats; FAsyncAudioDecompress* AudioDecompressor; uint8 bCanProcessAsync:1; uint8 bDecompressedFromOgg:1;
	uint8 bDynamicResource:1; UPROPERTY() uint8 bEnableAmplitudeEnvelopeAnalysis:1; UPROPERTY() uint8 bEnableBakedFFTAnalysis:1; UPROPERTY() uint8 bIsAmbisonics:1; uint8 bIsSourceBus:1; UPROPERTY() uint8 bLooping:1;
	UPROPERTY() uint8 bManualWordWrap:1; UPROPERTY() uint8 bMature:1; uint8 bProcedural:1; uint8 bRequiresStopFade:1; UPROPERTY() uint8 bSingleLine:1; UPROPERTY() uint8 bStreaming:1; uint8* CachedRealtimeFirstBuffer;
	UPROPERTY() TArray<int32> ChannelOffsets; UPROPERTY() TArray<int32> ChannelSizes; UPROPERTY() FString Comment; FGuid CompressedDataGuid; UPROPERTY() TArray<FSoundWaveEnvelopeTimeData> CookedEnvelopeTimeData;
	TEnumAsByte<EDecompressionType> DecompressionType; UPROPERTY() int32 EnvelopeFollowerAttackTime; UPROPERTY() int32 EnvelopeFollowerFrameSize; UPROPERTY() int32 EnvelopeFollowerReleaseTime; UPROPERTY() int32 FFTAnalysisAttackTime;
	UPROPERTY() int32 FFTAnalysisFrameSize; UPROPERTY() int32 FFTAnalysisReleaseTime; UPROPERTY() TArray<float> FrequenciesToAnalyze; UPROPERTY() ESoundWaveLoadingBehavior LoadingBehavior; UPROPERTY() float LUFS;
	UPROPERTY() int32 NumChannels; int32 NumPrecacheFrames; FThreadSafeCounter NumSourcesPlaying; UPROPERTY() TObjectPtr<USoundWave> OverrideSoundToUseForAnalysis; FCriticalSection OwnerLoadingBehaviorCacheCS; UPROPERTY() float Pitch;
	FCriticalSection RawDataCriticalSection; uint8* RawPCMData; int32 RawPCMDataSize; int32 ResourceID; UPROPERTY() float SamplePeakDB; UPROPERTY() FPerPlatformFloat SizeOfFirstAudioChunkInSeconds;
	UPROPERTY() TEnumAsByte<ESoundGroup> SoundGroup; UPROPERTY() int32 StreamingPriority; UPROPERTY() float SubtitlePriority; UPROPERTY() TArray<struct FSubtitleCue> Subtitles; int32 TrackedMemoryUsage;
	UPROPERTY() TArray<TObjectPtr<class UWaveformTransformationBase>> Transformations; UPROPERTY() uint8 TreatFileAsLoopingForAnalysis:1; UPROPERTY() float Volume;
	static FName GetCloudStreamingEnabledPropertyName(); static FName GetCloudStreamingPlatformSettingsPropertyName(); static FName GetCurvePropertyName(); static ESoundWaveLoadingBehavior GetDefaultLoadingBehavior();
	static const TCHAR* GetDefaultLoadingBehaviorCVarName(); static const FPlatformAudioCookOverrides* GetPlatformCompressionOverridesForCurrentPlatform();
	static FName GetPlatformSpecificFormat(FName Format, const FPlatformAudioCookOverrides* CompressionOverrides); static ITargetPlatform* GetRunningPlatform();
	void AddPlayingSource(); virtual void BeginCachePlatformData(); virtual void BeginGetCompressedData(FName Format, const FPlatformAudioCookOverrides* CompressionOverrides, const ITargetPlatform* InTargetPlatform);
	virtual void CachePlatformData(bool bAsyncCache); virtual bool CanVisualizeAsset() const; void CleanupCachedRunningPlatformData(); bool CleanupDecompressor(bool bForceCleanup);
	TArray<Audio::FTransformationPtr> CreateTransformations() const; virtual void FinishCachePlatformData(); void ForceRebuildPlatformData(); void FreeResources(bool bStopSoundsUsingThisResource);
	virtual int32 GeneratePCMData(uint8* PCMData, const int32 SamplesNeeded); bool GetChunkData(int32 ChunkIndex, uint8** OutChunkData, bool bMakeSureChunkIsLoaded);
	void GetChunkSizeStats(uint32& OutTotalBytesOfAudioData, uint32& OutMaxChunkBytesOfAudioData) const;
	virtual FByteBulkData* GetCompressedData(FName Format, const FPlatformAudioCookOverrides* CompressionOverrides, const ITargetPlatform* InTargetPlatform);
	SIZE_T GetCompressedDataSize(FName Format, const FPlatformAudioCookOverrides* CompressionOverrides); int32 GetCompressionQuality() const; UFUNCTION() TArray<FSoundWaveCuePoint> GetCuePoints() const;
	TArray<FSoundWaveCuePoint> GetCuePointsScaledForSampleRate(const float InSampleRate) const; virtual Audio::EAudioMixerStreamDataFormat::Type GetGeneratedPCMDataFormat() const; uint32 GetImportedSampleRate() const;
	bool GetImportedSoundWaveData(TArray<uint8>& OutRawPCMData, uint32& OutSampleRate, uint16& OutNumChannels) const; UCurveTable* GetInternalCurveData() const;
	bool GetInterpolatedCookedEnvelopeDataForTime(float InTime, uint32& InOutLastIndex, float& OutAmplitude, bool bLoop);
	bool GetInterpolatedCookedFFTDataForTime(float InTime, uint32& InOutLastIndex, TArray<FSoundWaveSpectralData>& OutData, bool bLoop); ESoundWaveLoadingBehavior GetLoadingBehavior(bool bCheckSoundClasses) const;
	UFUNCTION() TArray<FSoundWaveCuePoint> GetLoopRegions() const; uint32 GetNumChunks() const; uint32 GetNumFrames() const; ESoundWavePrecacheState GetPrecacheState() const; virtual bool GetRedrawThumbnail() const;
	const uint8* GetResourceData() const; int32 GetResourceSize() const; virtual int32 GetResourceSizeForFormat(FName Format); FName GetRuntimeFormat() const;
	float GetSampleRateForCompressionOverrides(const FPlatformAudioCookOverrides* CompressionOverrides) const; float GetSampleRateForCurrentPlatform() const; float GetSampleRateForTargetPlatform(const ITargetPlatform* TargetPlatform);
	uint32 GetSizeOfChunk(uint32 ChunkIndex) const; float GetSizeOfFirstAudioChunkInSeconds(const ITargetPlatform* InTargetPlatform) const; UFUNCTION() ESoundAssetCompressionType GetSoundAssetCompressionType() const;
	ESoundAssetCompressionType GetSoundAssetCompressionTypeEnum() const; TArray<FSoundWaveCuePoint> GetSoundWaveCuePoints() const; TArrayView<const uint8> GetZerothChunk(bool bForImmediatePlayback);
	FWaveInstance& HandleStart(FActiveSound& ActiveSound, const UPTRINT WaveInstanceHash) const; virtual bool HasCompressedData(FName Format, ITargetPlatform* TargetPlatform) const; bool HasError() const;
	bool HasInternalCurves() const; bool HasStreamingChunks(); virtual void InitAudioResource(FByteBulkData& CompressedData); virtual bool InitAudioResource(FName Format);
	void InvalidateCompressedData(bool bFreeResources, bool bRebuildStreamingChunks); void InvalidateSoundWaveIfNeccessary(); bool IsAsyncWorkComplete() const; bool IsCloudStreamingEnabled() const;
	bool IsCompressedDataReady(FName Format, const FPlatformAudioCookOverrides* CompressionOverrides) const; bool IsGeneratingAudio() const; bool IsLoadedFromCookedData() const; bool IsRetainingAudio(); virtual bool IsSeekable() const;
	bool IsStreaming(const TCHAR* PlatformName) const; bool IsStreaming(const FPlatformAudioCookOverrides& Overrides) const; bool LoadZerothChunk(); void LogBakedData(); virtual void OnBeginGenerate(); virtual void OnEndGenerate();
	void OverrideLoadingBehavior(ESoundWaveLoadingBehavior InLoadingBehavior); void OverwriteSoundWaveDataWithTransformationData(const TArrayView<TObjectPtr<UWaveformTransformationBase>> InTransformations); void PostImport();
	void ReleaseCompressedAudio(); void RemoveAudioResource(); void RemovePlayingSource(); void ResetError(); void ResetInvalidTemplateArguments(); void RetainCompressedAudio(bool bForceSync);
	void ScaleCuePointsForSampleRate(const float InSampleRate, TArray<FSoundWaveCuePoint>& InOutCuePoints) const; virtual void SerializeCookedPlatformData(FArchive& Ar);
	UFUNCTION() void SetAllCuePoints(TArray<FSoundWaveCuePoint> InCuePoints) const; void SetCloudStreamingEnabled(bool bEnabled); void SetCurveData(UCurveTable* InCurves); void SetError(const TCHAR* InErrorMsg);
	void SetImportedSampleRate(uint32 InImportedSampleRate); void SetInternalCurveData(UCurveTable* InCurves); void SetLoudnessValues(const float InLUFS, const float InSamplePeakDB); void SetNumFrames(uint32 InNumFrames);
	void SetPrecacheState(ESoundWavePrecacheState InState); virtual void SetRedrawThumbnail(bool bInRedraw); void SetSampleRate(uint32 InSampleRate, const bool bFromDecoders);
	UFUNCTION() void SetSoundAssetCompressionType(ESoundAssetCompressionType InSoundAssetCompressionType, bool bMarkDirty); void SetSoundWaveCuePoints(const TArray<FSoundWaveCuePoint>& InCuePoints); bool ShouldUseStreamCaching() const;
	void TriggerRecookForCloudStreaming(); void UpdatePlatformData(); virtual UCurveTable* GetCurveData() const; virtual float GetDuration() const; virtual bool GetSoundWavesWithCookedAnalysisData(TArray<USoundWave*>& OutSoundWaves);
	virtual float GetSubtitlePriority() const; virtual bool HasCookedAmplitudeEnvelopeData() const; virtual bool HasCookedFFTData() const; virtual bool IsPlayable() const; virtual bool IsProcedurallyGenerated() const;
	virtual bool SupportsSubtitles() const; virtual TSharedPtr<Audio::IProxyData> CreateProxyData(const Audio::FProxyDataInitParams& InitParams); virtual bool IsCompiling() const;
protected:
	uint8 bCachedSampleRateFromPlatformSettings:1; uint8 bLoadedFromCookedData:1; uint8 bNeedsThumbnailGeneration:1; uint8 bSampleRateManuallyReset:1; UPROPERTY() uint8 bSeekableStreaming:1; UPROPERTY() uint8 bUseBinkAudio:1;
	float CachedSampleRateOverride; UPROPERTY() int32 CompressionQuality; FThreadSafeCounter PrecacheState; UPROPERTY() ESoundAssetCompressionType SoundAssetCompressionType;
	virtual void SerializeCuePoints(FArchive& Ar, const bool bIsLoadingFromCookedArchive);
};

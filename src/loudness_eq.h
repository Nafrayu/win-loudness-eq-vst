/*
 * loudness_eq.h - Windows "Loudness Equalization" as a VST 2.4 effect.
 *
 * Thin VST wrapper around the clean-room DSP in leq.c.  The plugin is a
 * stereo effect with a single "Release" parameter (0..8, default 4).
 * It reports the algorithm's N-sample latency to the host.
 */
#ifndef LOUDNESS_EQ_H
#define LOUDNESS_EQ_H

#include "audioeffectx.h"
#include "leq.h"

#include <atomic>

class LoudnessEq : public AudioEffectX
{
public:
	explicit LoudnessEq(audioMasterCallback audioMaster);
	~LoudnessEq() override;

	void processReplacing(float** inputs, float** outputs, VstInt32 sampleFrames) override;
	void processDoubleReplacing(double** inputs, double** outputs, VstInt32 sampleFrames) override;

	void setParameter(VstInt32 index, float value) override;
	float getParameter(VstInt32 index) override;
	void getParameterName(VstInt32 index, char* text) override;
	void getParameterDisplay(VstInt32 index, char* text) override;
	void getParameterLabel(VstInt32 index, char* text) override;

	void setSampleRate(float sampleRate) override;
	void resume() override;

	bool getEffectName(char* name) override;
	bool getVendorString(char* text) override;
	bool getProductString(char* text) override;
	VstInt32 getVendorVersion() override;
	VstPlugCategory getPlugCategory() override;
	VstInt32 getGetTailSize() override;

	void setProgramName(char* name) override;
	void getProgramName(char* name) override;

private:
	enum {
		kChannels   = 2,
		kChunk      = 1024,
		kReleaseMax = 8
	};

	static unsigned releaseFromParam(float value);

	void initDsp(bool force);
	void applyRelease();
	void processChunk(const float* in, float* out, int frames);

	leq_t             m_leq;
	bool              m_ok;
	unsigned          m_rate;
	unsigned          m_release;
	std::atomic<int>  m_releaseParam;
	float             m_in[kChunk * kChannels];
	float             m_out[kChunk * kChannels];
	char              m_programName[kVstMaxProgNameLen + 1];
};

#endif /* LOUDNESS_EQ_H */

/*
 * loudness_eq.cpp - VST 2.4 wrapper for the Loudness Equalization DSP.
 *
 * The DSP (leq.c) works on interleaved float32 frames.  VST gives planar
 * buffers, so each process call is converted to interleaved chunks, run
 * through leq_process(), and converted back.  Internal buffers also make
 * in-place operation (outputs == inputs) safe.
 */
#include "loudness_eq.h"

#include <cmath>
#include <cstring>

LoudnessEq::LoudnessEq(audioMasterCallback audioMaster)
	: AudioEffectX(audioMaster, 1, 1)
	, m_leq()
	, m_ok(false)
	, m_rate(0)
	, m_release(LEQ_RELEASE_DEFAULT)
	, m_releaseParam(LEQ_RELEASE_DEFAULT)
{
	setNumInputs(kChannels);
	setNumOutputs(kChannels);
	setUniqueID(CCONST('L', 'e', 'q', 'V'));
	canProcessReplacing(true);
	canDoubleReplacing(true);

	vst_strncpy(m_programName, "Default", kVstMaxProgNameLen);

	initDsp(true);
}

LoudnessEq::~LoudnessEq()
{
	leq_free(&m_leq);
}

unsigned LoudnessEq::releaseFromParam(float value)
{
	if (!(value > 0.0f))
		return 0;
	if (value >= 1.0f)
		return kReleaseMax;

	const float scaled = value * (float)kReleaseMax;
	unsigned r = (unsigned)(scaled + 0.5f);
	return r > kReleaseMax ? kReleaseMax : r;
}

void LoudnessEq::initDsp(bool force)
{
	unsigned rate = (unsigned)(sampleRate + 0.5f);
	if (rate < 800)
		rate = 800;

	if (!force && m_ok && rate == m_rate)
		return;

	leq_free(&m_leq);
	m_release = (unsigned)m_releaseParam.load(std::memory_order_relaxed);
	m_ok = leq_init(&m_leq, rate, kChannels, m_release) == 0;
	m_rate = rate;

	setInitialDelay(m_ok ? (VstInt32)leq_latency(&m_leq) : 0);
}

void LoudnessEq::applyRelease()
{
	const int r = m_releaseParam.load(std::memory_order_relaxed);
	if ((unsigned)r != m_release) {
		m_release = (unsigned)r;
		leq_set_release(&m_leq, m_release);
	}
}

void LoudnessEq::processChunk(const float* in, float* out, int frames)
{
	leq_process(&m_leq, in, out, frames);
}

void LoudnessEq::processReplacing(float** inputs, float** outputs,
				  VstInt32 sampleFrames)
{
	if (sampleFrames <= 0)
		return;

	if (!m_ok) {
		for (int c = 0; c < kChannels; c++) {
			if (!outputs || !outputs[c])
				continue;
			if (inputs && inputs[c]) {
				if (outputs[c] != inputs[c])
					std::memmove(outputs[c], inputs[c],
						     (size_t)sampleFrames * sizeof(float));
			} else {
				std::memset(outputs[c], 0,
					    (size_t)sampleFrames * sizeof(float));
			}
		}
		return;
	}

	applyRelease();

	for (VstInt32 off = 0; off < sampleFrames; off += kChunk) {
		const int n = sampleFrames - off < kChunk
			      ? (int)(sampleFrames - off) : (int)kChunk;

		for (int i = 0; i < n; i++) {
			m_in[i * kChannels + 0] =
				(inputs && inputs[0]) ? inputs[0][off + i] : 0.0f;
			m_in[i * kChannels + 1] =
				(inputs && inputs[1]) ? inputs[1][off + i] : 0.0f;
		}

		processChunk(m_in, m_out, n);

		for (int i = 0; i < n; i++) {
			if (outputs && outputs[0])
				outputs[0][off + i] = m_out[i * kChannels + 0];
			if (outputs && outputs[1])
				outputs[1][off + i] = m_out[i * kChannels + 1];
		}
	}
}

void LoudnessEq::processDoubleReplacing(double** inputs, double** outputs,
					VstInt32 sampleFrames)
{
	if (sampleFrames <= 0)
		return;

	if (!m_ok) {
		for (int c = 0; c < kChannels; c++) {
			if (!outputs || !outputs[c])
				continue;
			if (inputs && inputs[c]) {
				if (outputs[c] != inputs[c])
					std::memmove(outputs[c], inputs[c],
						     (size_t)sampleFrames * sizeof(double));
			} else {
				std::memset(outputs[c], 0,
					    (size_t)sampleFrames * sizeof(double));
			}
		}
		return;
	}

	applyRelease();

	for (VstInt32 off = 0; off < sampleFrames; off += kChunk) {
		const int n = sampleFrames - off < kChunk
			      ? (int)(sampleFrames - off) : (int)kChunk;

		for (int i = 0; i < n; i++) {
			m_in[i * kChannels + 0] =
				(inputs && inputs[0]) ? (float)inputs[0][off + i] : 0.0f;
			m_in[i * kChannels + 1] =
				(inputs && inputs[1]) ? (float)inputs[1][off + i] : 0.0f;
		}

		processChunk(m_in, m_out, n);

		for (int i = 0; i < n; i++) {
			if (outputs && outputs[0])
				outputs[0][off + i] = (double)m_out[i * kChannels + 0];
			if (outputs && outputs[1])
				outputs[1][off + i] = (double)m_out[i * kChannels + 1];
		}
	}
}

void LoudnessEq::setParameter(VstInt32 index, float value)
{
	if (index == 0)
		m_releaseParam.store((int)releaseFromParam(value),
				     std::memory_order_relaxed);
}

float LoudnessEq::getParameter(VstInt32 index)
{
	if (index != 0)
		return 0.0f;
	return (float)m_releaseParam.load(std::memory_order_relaxed) /
	       (float)kReleaseMax;
}

void LoudnessEq::getParameterName(VstInt32 index, char* text)
{
	if (index == 0)
		vst_strncpy(text, "Release", kVstMaxParamStrLen);
	else
		*text = 0;
}

void LoudnessEq::getParameterDisplay(VstInt32 index, char* text)
{
	if (index == 0)
		int2string((VstInt32)m_releaseParam.load(std::memory_order_relaxed),
			   text, kVstMaxParamStrLen);
	else
		*text = 0;
}

void LoudnessEq::getParameterLabel(VstInt32 index, char* text)
{
	(void)index;
	*text = 0;
}

void LoudnessEq::setSampleRate(float rate)
{
	AudioEffect::setSampleRate(rate);
	initDsp(true);
}

void LoudnessEq::resume()
{
	initDsp(true);
}

bool LoudnessEq::getEffectName(char* name)
{
	vst_strncpy(name, "Loudness Equalization", kVstMaxEffectNameLen);
	return true;
}

bool LoudnessEq::getVendorString(char* text)
{
	vst_strncpy(text, "pw-loudness-eq", kVstMaxVendorStrLen);
	return true;
}

bool LoudnessEq::getProductString(char* text)
{
	vst_strncpy(text, "Loudness Equalization", kVstMaxProductStrLen);
	return true;
}

VstInt32 LoudnessEq::getVendorVersion()
{
	return 1000;
}

VstPlugCategory LoudnessEq::getPlugCategory()
{
	return kPlugCategEffect;
}

VstInt32 LoudnessEq::getGetTailSize()
{
	return m_ok ? (VstInt32)leq_latency(&m_leq) : 0;
}

void LoudnessEq::setProgramName(char* name)
{
	vst_strncpy(m_programName, name, kVstMaxProgNameLen);
}

void LoudnessEq::getProgramName(char* name)
{
	vst_strncpy(name, m_programName, kVstMaxProgNameLen);
}

AudioEffect* createEffectInstance(audioMasterCallback audioMaster)
{
	return new LoudnessEq(audioMaster);
}

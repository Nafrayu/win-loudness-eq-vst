/*
 * test_plugin.cpp - smoke test for win-loudness-eq.dll.
 *
 * Loads the built VST2 plugin, checks its metadata/parameters, verifies the
 * reported latency with an impulse, and compares its output against a direct
 * call to the reference DSP in src/leq.c.
 */
#include "pluginterfaces/vst2.x/aeffectx.h"
#include "leq.h"

#include <windows.h>

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

typedef AEffect* (*VstMainProc)(audioMasterCallback);

static int failures;

#define CHECK(cond, ...) do { \
	if (!(cond)) { \
		failures++; \
		std::printf("FAIL: "); \
		std::printf(__VA_ARGS__); \
		std::printf("\n"); \
	} \
} while (0)

static VstIntPtr VSTCALLBACK hostCallback(AEffect*, VstInt32 opcode, VstInt32,
					  VstIntPtr, void*, float)
{
	if (opcode == audioMasterVersion)
		return 2400;
	return 0;
}

static uint32_t rngState = 0x12345678u;
static float frand()
{
	rngState = rngState * 1664525u + 1013904223u;
	return (float)((int32_t)(rngState >> 8)) / 16777216.0f;
}

static void checkLatency(AEffect* e, float rate, VstInt32 want)
{
	e->dispatcher(e, effSetSampleRate, 0, 0, nullptr, rate);
	e->dispatcher(e, effMainsChanged, 0, 1, nullptr, 0.0f);
	CHECK(e->initialDelay == want,
	      "rate %.0f: initialDelay %d != %d", rate,
	      (int)e->initialDelay, (int)want);
}

int main(int argc, char** argv)
{
	const char* dllPath = argc > 1 ? argv[1] : "build\\win-loudness-eq.dll";

	HMODULE mod = LoadLibraryA(dllPath);
	if (!mod) {
		std::printf("FAIL: LoadLibrary(%s) error %lu\n", dllPath,
			    (unsigned long)GetLastError());
		return 1;
	}

	VstMainProc mainProc = (VstMainProc)(void*)GetProcAddress(mod,
								  "VSTPluginMain");
	CHECK(mainProc != nullptr, "VSTPluginMain not exported");
	if (!mainProc)
		return 1;

	AEffect* e = mainProc(hostCallback);
	CHECK(e != nullptr, "VSTPluginMain returned null");
	if (!e)
		return 1;

	CHECK(e->magic == kEffectMagic, "bad magic");
	CHECK(e->numInputs == 2, "numInputs %d != 2", (int)e->numInputs);
	CHECK(e->numOutputs == 2, "numOutputs %d != 2", (int)e->numOutputs);
	CHECK(e->numParams == 1, "numParams %d != 1", (int)e->numParams);
	CHECK(e->initialDelay == 512, "initialDelay %d != 512",
	      (int)e->initialDelay);

	char buf[128];
	e->dispatcher(e, effGetEffectName, 0, 0, buf, 0.0f);
	CHECK(std::strcmp(buf, "Loudness Equalization") == 0,
	      "effect name '%s'", buf);
	e->dispatcher(e, effGetVendorString, 0, 0, buf, 0.0f);
	CHECK(std::strcmp(buf, "pw-loudness-eq") == 0, "vendor '%s'", buf);
	e->dispatcher(e, effGetProductString, 0, 0, buf, 0.0f);
	CHECK(std::strcmp(buf, "Loudness Equalization") == 0, "product '%s'",
	      buf);

	buf[0] = 0;
	e->dispatcher(e, effGetParamName, 0, 0, buf, 0.0f);
	CHECK(std::strcmp(buf, "Release") == 0, "param name '%s'", buf);
	CHECK(std::fabs(e->getParameter(e, 0) - 0.5f) < 1e-6f,
	      "default parameter %f != 0.5", e->getParameter(e, 0));
	buf[0] = 0;
	e->dispatcher(e, effGetParamDisplay, 0, 0, buf, 0.0f);
	CHECK(std::strcmp(buf, "4") == 0, "default display '%s'", buf);

	e->setParameter(e, 0, 0.0f);
	CHECK(std::fabs(e->getParameter(e, 0)) < 1e-6f, "param 0 -> 0");
	e->setParameter(e, 0, 1.0f);
	CHECK(std::fabs(e->getParameter(e, 0) - 1.0f) < 1e-6f, "param 1 -> 1");
	e->setParameter(e, 0, 0.5f);

	checkLatency(e, 48000.0f, 512);
	checkLatency(e, 44100.0f, 512);
	checkLatency(e, 96000.0f, 1024);
	checkLatency(e, 192000.0f, 2048);

	/* Impulse must emerge exactly N samples later. */
	{
		const int total = 4096, at = 123, N = 512;
		float* in[2];
		float* out[2];
		float il[4096] = {0}, ir[4096] = {0};
		float ol[4096] = {0}, orr[4096] = {0};
		in[0] = il; in[1] = ir; out[0] = ol; out[1] = orr;
		il[at] = 0.5f;

		checkLatency(e, 48000.0f, 512);
		e->processReplacing(e, in, out, total);

		int first = -1;
		for (int i = 0; i < total; i++) {
			if (ol[i] != 0.0f) { first = i; break; }
		}
		CHECK(first == at + N, "impulse at %d came out at %d (want %d)",
		      at, first, at + N);
		for (int i = 0; i < total; i++)
			CHECK(orr[i] == 0.0f, "right channel not silent at %d", i);
	}

	/* The same latency check through the double-precision path. */
	{
		const int total = 4096, at = 123, N = 512;
		double il[4096] = {0}, ir[4096] = {0};
		double ol[4096] = {0}, orr[4096] = {0};
		double* in[2] = {il, ir};
		double* out[2] = {ol, orr};
		il[at] = 0.5;

		checkLatency(e, 48000.0f, 512);
		e->processDoubleReplacing(e, in, out, total);

		int first = -1;
		for (int i = 0; i < total; i++) {
			if (ol[i] != 0.0) { first = i; break; }
		}
		CHECK(first == at + N,
		      "double impulse at %d came out at %d (want %d)",
		      at, first, at + N);
	}

	/* Compare against the reference DSP over a longer random signal. */
	{
		const unsigned rate = 48000;
		const int nch = 2, total = rate;
		float* in[2];
		float* out[2];
		float* il = (float*)std::malloc((size_t)total * sizeof(float));
		float* ir = (float*)std::malloc((size_t)total * sizeof(float));
		float* ol = (float*)std::malloc((size_t)total * sizeof(float));
		float* orr = (float*)std::malloc((size_t)total * sizeof(float));
		float* ref = (float*)std::malloc((size_t)total * nch * sizeof(float));
		in[0] = il; in[1] = ir; out[0] = ol; out[1] = orr;

		for (int i = 0; i < total; i++) {
			il[i] = frand() * 0.5f;
			ir[i] = frand() * 0.5f;
		}

		checkLatency(e, (float)rate, 512);

		static const int chunks[] = { 37, 1, 512, 1000, 1024, 4096, 256 };
		int off = 0, ci = 0;
		while (off < total) {
			int n = chunks[ci++ % (int)(sizeof(chunks) / sizeof(chunks[0]))];
			if (n > total - off)
				n = total - off;
			in[0] = il + off;
			in[1] = ir + off;
			out[0] = ol;
			out[1] = orr;
			e->processReplacing(e, in, out, n);
			for (int i = 0; i < n; i++) {
				ref[(size_t)(off + i) * nch + 0] = ol[i];
				ref[(size_t)(off + i) * nch + 1] = orr[i];
			}
			off += n;
		}

		leq_t s;
		CHECK(leq_init(&s, rate, nch, 4) == 0, "leq_init failed");
		float* rin = (float*)std::malloc((size_t)total * nch * sizeof(float));
		float* rout = (float*)std::malloc((size_t)total * nch * sizeof(float));
		for (int i = 0; i < total; i++) {
			rin[(size_t)i * nch + 0] = il[i];
			rin[(size_t)i * nch + 1] = ir[i];
		}
		off = 0; ci = 0;
		while (off < total) {
			int n = chunks[ci++ % (int)(sizeof(chunks) / sizeof(chunks[0]))];
			if (n > total - off)
				n = total - off;
			leq_process(&s, rin + (size_t)off * nch,
				    rout + (size_t)off * nch, n);
			off += n;
		}

		float maxDiff = 0.0f;
		size_t firstDiff = (size_t)-1;
		for (size_t i = 0; i < (size_t)total * nch; i++) {
			const float d = std::fabs(ref[i] - rout[i]);
			if (d > maxDiff)
				maxDiff = d;
			if (d > 1e-6f && firstDiff == (size_t)-1)
				firstDiff = i;
		}
		if (firstDiff != (size_t)-1)
			std::printf("first diff frame %zu ch %zu: plugin %.9g ref %.9g\n",
				    firstDiff / nch, firstDiff % nch,
				    ref[firstDiff], rout[firstDiff]);
		CHECK(maxDiff < 1e-6f, "plugin/reference max diff %g", maxDiff);
		std::printf("plugin/reference max diff: %.3g\n", maxDiff);

		leq_free(&s);
		std::free(il); std::free(ir); std::free(ol); std::free(orr);
		std::free(ref); std::free(rin); std::free(rout);
	}

	e->dispatcher(e, effClose, 0, 0, nullptr, 0.0f);
	FreeLibrary(mod);

	std::printf("%s (%d failures)\n", failures ? "FAILED" : "OK", failures);
	return failures != 0;
}

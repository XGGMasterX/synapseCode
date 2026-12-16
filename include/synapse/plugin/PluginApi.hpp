#pragma once

#include <cstddef>
#include <cstdint>

#define SYNAPSE_PLUGIN_ABI_VERSION 1u

#ifdef _WIN32
#define SYNAPSE_PLUGIN_EXPORT __declspec(dllexport)
#else
#define SYNAPSE_PLUGIN_EXPORT __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C" {
#endif

struct SynapsePluginDescriptor {
    uint32_t abiVersion;
    const char* id;
    const char* name;
    const char* version;
    const char* description;
};

struct SynapseCommandSpec {
    const char* id;
    const char* title;
    const char* description;
    const char* shortcutHint;
};

struct SynapseDocumentView {
    const char* path;
    const char* languageId;
    const char* content;
    size_t contentLength;
    int tabSize;
};

struct SynapseHostCallbacks {
    void* hostHandle;
    bool (*setDocumentContent)(void* hostHandle, const char* path, const char* newContent, size_t length);
    bool (*stageAgentReview)(void* hostHandle, const char* path, const char* newContent, size_t length, const char* sourceName);
    void (*logMessage)(void* hostHandle, const char* message);
};

typedef uint32_t (*SynapsePluginAbiVersionFn)();
typedef const SynapsePluginDescriptor* (*SynapsePluginDescribeFn)();
typedef bool (*SynapsePluginInitFn)(const SynapseHostCallbacks* host);
typedef size_t (*SynapsePluginCommandCountFn)();
typedef const SynapseCommandSpec* (*SynapsePluginCommandAtFn)(size_t index);
typedef bool (*SynapsePluginExecuteFn)(
    const char* commandId,
    const SynapseDocumentView* doc,
    const char* argsJson,
    char* errorBuf,
    size_t errorBufSize);
typedef void (*SynapsePluginShutdownFn)();

#ifdef __cplusplus
}
#endif

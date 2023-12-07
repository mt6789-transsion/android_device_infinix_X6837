#pragma once

#include <cutils/native_handle.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum AIMapper_Error : int32_t {
    AIMAPPER_ERROR_NONE = 0,
    AIMAPPER_ERROR_BAD_DESCRIPTOR = 1,
    AIMAPPER_ERROR_BAD_BUFFER = 2,
    AIMAPPER_ERROR_BAD_VALUE = 3,
    AIMAPPER_ERROR_NO_RESOURCES = 5,
    AIMAPPER_ERROR_UNSUPPORTED = 7,
} AIMapper_Error;

typedef struct ARect {
    int32_t left;
    int32_t top;
    int32_t right;
    int32_t bottom;
} ARect;

typedef struct AIMapper_MetadataType {
    const char* name;
    int64_t value;
} AIMapper_MetadataType;

typedef struct AIMapper_MetadataTypeDescription {
    AIMapper_MetadataType metadataType;
    const char* description;
    bool isGettable;
    bool isSettable;
} AIMapper_MetadataTypeDescription;

typedef void (*AIMapper_DumpBufferCallback)(void* context,
                                            AIMapper_MetadataType metadataType,
                                            const void* value,
                                            size_t valueSize);
typedef void (*AIMapper_BeginDumpBufferCallback)(void* context);

typedef struct AIMapper_v5 {
    AIMapper_Error (*importBuffer)(const native_handle_t* handle,
                                   buffer_handle_t* outBufferHandle);
    AIMapper_Error (*freeBuffer)(buffer_handle_t buffer);
    AIMapper_Error (*getTransportSize)(buffer_handle_t buffer,
                                       uint32_t* outNumFds,
                                       uint32_t* outNumInts);
    AIMapper_Error (*lock)(buffer_handle_t buffer,
                           uint64_t cpuUsage,
                           ARect accessRegion,
                           int acquireFence,
                           void** outData);
    AIMapper_Error (*unlock)(buffer_handle_t buffer, int* releaseFence);
    AIMapper_Error (*flushLockedBuffer)(buffer_handle_t buffer);
    AIMapper_Error (*rereadLockedBuffer)(buffer_handle_t buffer);
    int32_t (*getMetadata)(buffer_handle_t buffer,
                           AIMapper_MetadataType metadataType,
                           void* outData,
                           size_t outDataSize);
    int32_t (*getStandardMetadata)(buffer_handle_t buffer,
                                   int64_t standardMetadataType,
                                   void* outData,
                                   size_t outDataSize);
    AIMapper_Error (*setMetadata)(buffer_handle_t buffer,
                                  AIMapper_MetadataType metadataType,
                                  const void* metadata,
                                  size_t metadataSize);
    AIMapper_Error (*setStandardMetadata)(buffer_handle_t buffer,
                                          int64_t standardMetadataType,
                                          const void* metadata,
                                          size_t metadataSize);
    AIMapper_Error (*listSupportedMetadataTypes)(
            const AIMapper_MetadataTypeDescription* const* outList,
            size_t* outListSize);
    AIMapper_Error (*dumpBuffer)(buffer_handle_t buffer,
                                 AIMapper_DumpBufferCallback dumpCallback,
                                 void* context);
    AIMapper_Error (*dumpAllBuffers)(AIMapper_BeginDumpBufferCallback beginDumpCallback,
                                     AIMapper_DumpBufferCallback dumpCallback,
                                     void* context);
    AIMapper_Error (*getReservedRegion)(buffer_handle_t buffer,
                                        void** outReservedRegion,
                                        uint64_t* outReservedSize);
} AIMapper_v5;

typedef struct AIMapper {
    alignas(alignof(max_align_t)) uint32_t version;
    AIMapper_v5 v5;
} AIMapper;

static_assert(sizeof(AIMapper) == 0x80, "AIMapper v5 ABI size mismatch");
static_assert(alignof(AIMapper) == alignof(max_align_t), "AIMapper v5 ABI alignment mismatch");

typedef AIMapper_Error (*AIMapper_loadIMapperFn)(AIMapper** outImplementation);

#ifdef __cplusplus
}
#endif

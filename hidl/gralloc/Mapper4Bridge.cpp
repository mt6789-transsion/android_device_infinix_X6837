#define LOG_TAG "Mapper4Bridge"

#include "AIMapper5Abi.h"

#include <android/hardware/graphics/mapper/4.0/IMapper.h>
#include <cutils/native_handle.h>
#include <dlfcn.h>
#include <gralloctypes/Gralloc4.h>
#include <log/log.h>
#include <unistd.h>

#include <cstring>
#include <vector>

namespace android::hardware::graphics::mapper::V4_0::implementation {

using ::android::hardware::hidl_handle;
using ::android::hardware::hidl_string;
using ::android::hardware::hidl_vec;
using ::android::hardware::Return;
using ::android::hardware::Void;
using ::android::hardware::graphics::mapper::V4_0::BufferDescriptor;
using ::android::hardware::graphics::mapper::V4_0::Error;
using ::android::hardware::graphics::mapper::V4_0::IMapper;

namespace {

Error toHidlError(AIMapper_Error err) {
    switch (err) {
        case AIMAPPER_ERROR_NONE:
            return Error::NONE;
        case AIMAPPER_ERROR_BAD_DESCRIPTOR:
            return Error::BAD_DESCRIPTOR;
        case AIMAPPER_ERROR_BAD_BUFFER:
            return Error::BAD_BUFFER;
        case AIMAPPER_ERROR_BAD_VALUE:
            return Error::BAD_VALUE;
        case AIMAPPER_ERROR_NO_RESOURCES:
            return Error::NO_RESOURCES;
        case AIMAPPER_ERROR_UNSUPPORTED:
        default:
            return Error::UNSUPPORTED;
    }
}

AIMapper* loadVendorMapper5() {
    static AIMapper* sMapper = []() -> AIMapper* {
        static const char* kPaths[] = {
                "/vendor/lib64/hw/mapper.mediatek.so",
                "/vendor/lib64/hw/mt6789/mapper.mediatek.so",
                "mapper.mediatek.so",
        };
        void* handle = nullptr;
        for (const char* path : kPaths) {
            handle = dlopen(path, RTLD_LOCAL | RTLD_NOW);
            if (handle) {
                ALOGI("Loaded Mapper5 backend: %s", path);
                break;
            }
        }
        if (!handle) {
            ALOGE("Failed to dlopen mapper.mediatek.so: %s", dlerror());
            return nullptr;
        }
        auto loadFn = reinterpret_cast<AIMapper_loadIMapperFn>(
                dlsym(handle, "AIMapper_loadIMapper"));
        if (!loadFn) {
            ALOGE("dlsym(AIMapper_loadIMapper) failed: %s", dlerror());
            return nullptr;
        }
        AIMapper* mapper = nullptr;
        AIMapper_Error err = loadFn(&mapper);
        if (err != AIMAPPER_ERROR_NONE || !mapper || mapper->version < 5) {
            ALOGE("AIMapper_loadIMapper failed: err=%d mapper=%p version=%u",
                  err, mapper, mapper ? mapper->version : 0);
            return nullptr;
        }
        ALOGI("Initialized AIMapper v%u bridge for HIDL IMapper@4.0", mapper->version);
        return mapper;
    }();
    return sMapper;
}

}  // namespace

class Mapper4Bridge : public IMapper {
  public:
    explicit Mapper4Bridge(AIMapper* mapper) : mMapper(mapper) {}

    Return<void> createDescriptor(const BufferDescriptorInfo& description,
                                  createDescriptor_cb _hidl_cb) override {
        hidl_vec<uint8_t> descriptor;
        ::android::status_t status =
                ::android::gralloc4::encodeBufferDescriptorInfo(description, &descriptor);
        if (status != ::android::OK) {
            _hidl_cb(Error::BAD_VALUE, {});
            return Void();
        }
        _hidl_cb(Error::NONE, descriptor);
        return Void();
    }

    Return<void> importBuffer(const hidl_handle& rawHandle,
                              importBuffer_cb _hidl_cb) override {
        if (!rawHandle.getNativeHandle()) {
            _hidl_cb(Error::BAD_BUFFER, nullptr);
            return Void();
        }
        buffer_handle_t imported = nullptr;
        AIMapper_Error err = mMapper->v5.importBuffer(rawHandle.getNativeHandle(), &imported);
        _hidl_cb(toHidlError(err), const_cast<native_handle_t*>(imported));
        return Void();
    }

    Return<Error> freeBuffer(void* buffer) override {
        if (!buffer) {
            return Error::BAD_BUFFER;
        }
        return toHidlError(mMapper->v5.freeBuffer(static_cast<buffer_handle_t>(buffer)));
    }

    Return<Error> validateBufferSize(void* buffer,
                                     const BufferDescriptorInfo& /*description*/,
                                     uint32_t /*stride*/) override {
        return buffer ? Error::NONE : Error::BAD_BUFFER;
    }

    Return<void> getTransportSize(void* buffer, getTransportSize_cb _hidl_cb) override {
        if (!buffer) {
            _hidl_cb(Error::BAD_BUFFER, 0, 0);
            return Void();
        }
        uint32_t numFds = 0;
        uint32_t numInts = 0;
        AIMapper_Error err = mMapper->v5.getTransportSize(
                static_cast<buffer_handle_t>(buffer), &numFds, &numInts);
        _hidl_cb(toHidlError(err), numFds, numInts);
        return Void();
    }

    Return<void> lock(void* buffer, uint64_t cpuUsage, const Rect& accessRegion,
                      const hidl_handle& acquireFence, lock_cb _hidl_cb) override {
        if (!buffer) {
            _hidl_cb(Error::BAD_BUFFER, nullptr);
            return Void();
        }
        int fenceFd = -1;
        const native_handle_t* fh = acquireFence.getNativeHandle();
        if (fh && fh->numFds > 0 && fh->data[0] >= 0) {
            fenceFd = dup(fh->data[0]);
        }
        ARect rect = {
                accessRegion.left,
                accessRegion.top,
                accessRegion.left + accessRegion.width,
                accessRegion.top + accessRegion.height,
        };
        void* data = nullptr;
        AIMapper_Error err = mMapper->v5.lock(
                static_cast<buffer_handle_t>(buffer), cpuUsage, rect, fenceFd, &data);
        _hidl_cb(toHidlError(err), data);
        return Void();
    }

    Return<void> unlock(void* buffer, unlock_cb _hidl_cb) override {
        if (!buffer) {
            _hidl_cb(Error::BAD_BUFFER, nullptr);
            return Void();
        }
        int releaseFence = -1;
        AIMapper_Error err = mMapper->v5.unlock(
                static_cast<buffer_handle_t>(buffer), &releaseFence);
        if (err != AIMAPPER_ERROR_NONE) {
            if (releaseFence >= 0) close(releaseFence);
            _hidl_cb(toHidlError(err), nullptr);
            return Void();
        }
        if (releaseFence >= 0) {
            NATIVE_HANDLE_DECLARE_STORAGE(fenceStorage, 1, 0);
            native_handle_t* h = native_handle_init(fenceStorage, 1, 0);
            h->data[0] = releaseFence;
            _hidl_cb(Error::NONE, hidl_handle(h));
            close(releaseFence);
        } else {
            _hidl_cb(Error::NONE, nullptr);
        }
        return Void();
    }

    Return<void> flushLockedBuffer(void* buffer, flushLockedBuffer_cb _hidl_cb) override {
        if (!buffer) {
            _hidl_cb(Error::BAD_BUFFER, nullptr);
            return Void();
        }
        AIMapper_Error err = mMapper->v5.flushLockedBuffer(static_cast<buffer_handle_t>(buffer));
        _hidl_cb(toHidlError(err), nullptr);
        return Void();
    }

    Return<Error> rereadLockedBuffer(void* buffer) override {
        if (!buffer) {
            return Error::BAD_BUFFER;
        }
        return toHidlError(mMapper->v5.rereadLockedBuffer(static_cast<buffer_handle_t>(buffer)));
    }

    Return<void> isSupported(const BufferDescriptorInfo& /*description*/,
                             isSupported_cb _hidl_cb) override {
        _hidl_cb(Error::NONE, true);
        return Void();
    }

    Return<void> get(void* buffer, const MetadataType& metadataType,
                     get_cb _hidl_cb) override {
        if (!buffer) {
            _hidl_cb(Error::BAD_BUFFER, {});
            return Void();
        }
        auto bufHandle = static_cast<buffer_handle_t>(buffer);
        std::vector<uint8_t> out(256);
        int32_t ret = -AIMAPPER_ERROR_UNSUPPORTED;

        auto query = [&](void* ptr, size_t size) -> int32_t {
            if (::android::gralloc4::isStandardMetadataType(metadataType)) {
                return mMapper->v5.getStandardMetadata(bufHandle, metadataType.value, ptr, size);
            }
            AIMapper_MetadataType mt = {metadataType.name.c_str(), metadataType.value};
            return mMapper->v5.getMetadata(bufHandle, mt, ptr, size);
        };

        ret = query(out.data(), out.size());
        if (ret > static_cast<int32_t>(out.size())) {
            out.resize(static_cast<size_t>(ret));
            ret = query(out.data(), out.size());
        }
        if (ret < 0) {
            _hidl_cb(toHidlError(static_cast<AIMapper_Error>(-ret)), {});
            return Void();
        }
        hidl_vec<uint8_t> result(static_cast<size_t>(ret));
        if (ret > 0) {
            memcpy(result.data(), out.data(), static_cast<size_t>(ret));
        }
        _hidl_cb(Error::NONE, result);
        return Void();
    }

    Return<Error> set(void* buffer, const MetadataType& metadataType,
                      const hidl_vec<uint8_t>& metadata) override {
        if (!buffer) {
            return Error::BAD_BUFFER;
        }
        auto bufHandle = static_cast<buffer_handle_t>(buffer);
        if (::android::gralloc4::isStandardMetadataType(metadataType)) {
            return toHidlError(mMapper->v5.setStandardMetadata(
                    bufHandle, metadataType.value, metadata.data(), metadata.size()));
        }
        AIMapper_MetadataType mt = {metadataType.name.c_str(), metadataType.value};
        return toHidlError(mMapper->v5.setMetadata(
                bufHandle, mt, metadata.data(), metadata.size()));
    }

    Return<void> getFromBufferDescriptorInfo(
            const BufferDescriptorInfo& /*description*/,
            const MetadataType& /*metadataType*/,
            getFromBufferDescriptorInfo_cb _hidl_cb) override {
        _hidl_cb(Error::UNSUPPORTED, {});
        return Void();
    }

    Return<void> listSupportedMetadataTypes(
            listSupportedMetadataTypes_cb _hidl_cb) override {
        const AIMapper_MetadataTypeDescription* list = nullptr;
        size_t count = 0;
        AIMapper_Error err = mMapper->v5.listSupportedMetadataTypes(&list, &count);
        if (err != AIMAPPER_ERROR_NONE) {
            _hidl_cb(toHidlError(err), {});
            return Void();
        }
        hidl_vec<MetadataTypeDescription> out(count);
        for (size_t i = 0; i < count; ++i) {
            out[i].metadataType.name = list[i].metadataType.name ? list[i].metadataType.name : "";
            out[i].metadataType.value = list[i].metadataType.value;
            out[i].description = list[i].description ? list[i].description : "";
            out[i].isGettable = list[i].isGettable;
            out[i].isSettable = list[i].isSettable;
        }
        _hidl_cb(Error::NONE, out);
        return Void();
    }

    Return<void> dumpBuffer(void* /*buffer*/, dumpBuffer_cb _hidl_cb) override {
        _hidl_cb(Error::UNSUPPORTED, {});
        return Void();
    }

    Return<void> dumpBuffers(dumpBuffers_cb _hidl_cb) override {
        _hidl_cb(Error::NONE, {});
        return Void();
    }

    Return<void> getReservedRegion(void* buffer, getReservedRegion_cb _hidl_cb) override {
        if (!buffer) {
            _hidl_cb(Error::BAD_BUFFER, nullptr, 0);
            return Void();
        }
        void* region = nullptr;
        uint64_t size = 0;
        AIMapper_Error err = mMapper->v5.getReservedRegion(
                static_cast<buffer_handle_t>(buffer), &region, &size);
        _hidl_cb(toHidlError(err), region, size);
        return Void();
    }

  private:
    AIMapper* mMapper;
};

}  // namespace android::hardware::graphics::mapper::V4_0::implementation

extern "C" android::hardware::graphics::mapper::V4_0::IMapper* HIDL_FETCH_IMapper(
        const char* /*name*/) {
    AIMapper* mapper = android::hardware::graphics::mapper::V4_0::implementation::loadVendorMapper5();
    if (!mapper) {
        return nullptr;
    }
    return new android::hardware::graphics::mapper::V4_0::implementation::Mapper4Bridge(mapper);
}

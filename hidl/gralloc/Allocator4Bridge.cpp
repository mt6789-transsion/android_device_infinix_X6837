#define LOG_TAG "Allocator4Bridge"

#include <aidl/android/hardware/graphics/allocator/AllocationError.h>
#include <aidl/android/hardware/graphics/allocator/AllocationResult.h>
#include <aidl/android/hardware/graphics/allocator/BufferDescriptorInfo.h>
#include <aidl/android/hardware/graphics/allocator/IAllocator.h>
#include <android/binder_manager.h>
#include <android/binder_process.h>
#include <android/hardware/graphics/allocator/4.0/IAllocator.h>
#include <android/hardware/graphics/mapper/4.0/IMapper.h>
#include <cutils/native_handle.h>
#include <gralloctypes/Gralloc4.h>
#include <hidl/HidlTransportSupport.h>
#include <log/log.h>
#include <unistd.h>

#include <algorithm>
#include <cstring>
#include <memory>
#include <mutex>
#include <vector>

namespace {

using AidlIAllocator = ::aidl::android::hardware::graphics::allocator::IAllocator;
using AidlBufferDescriptorInfo =
        ::aidl::android::hardware::graphics::allocator::BufferDescriptorInfo;
using AidlAllocationResult = ::aidl::android::hardware::graphics::allocator::AllocationResult;
using AidlAllocationError = ::aidl::android::hardware::graphics::allocator::AllocationError;
using AidlPixelFormat = ::aidl::android::hardware::graphics::common::PixelFormat;
using AidlBufferUsage = ::aidl::android::hardware::graphics::common::BufferUsage;
using AidlExtendableType = ::aidl::android::hardware::graphics::common::ExtendableType;
using AidlNativeHandle = ::aidl::android::hardware::common::NativeHandle;

using HidlIAllocator = ::android::hardware::graphics::allocator::V4_0::IAllocator;
using HidlError = ::android::hardware::graphics::mapper::V4_0::Error;
using HidlBufferDescriptorInfo =
        ::android::hardware::graphics::mapper::V4_0::IMapper::BufferDescriptorInfo;
using ::android::hardware::hidl_handle;
using ::android::hardware::hidl_vec;
using ::android::hardware::Return;
using ::android::hardware::Void;

HidlError toHidlError(int32_t aidlErr) {
    switch (static_cast<AidlAllocationError>(aidlErr)) {
        case AidlAllocationError::BAD_DESCRIPTOR:
            return HidlError::BAD_DESCRIPTOR;
        case AidlAllocationError::NO_RESOURCES:
            return HidlError::NO_RESOURCES;
        case AidlAllocationError::UNSUPPORTED:
            return HidlError::UNSUPPORTED;
        default:
            return HidlError::NO_RESOURCES;
    }
}

native_handle_t* nativeHandleFromAidl(const AidlNativeHandle& nh) {
    native_handle_t* h = native_handle_create(
            static_cast<int>(nh.fds.size()), static_cast<int>(nh.ints.size()));
    if (!h) return nullptr;
    for (size_t i = 0; i < nh.fds.size(); ++i) {
        h->data[i] = dup(nh.fds[i].get());
    }
    if (!nh.ints.empty()) {
        memcpy(&h->data[nh.fds.size()], nh.ints.data(), nh.ints.size() * sizeof(int));
    }
    return h;
}

class Allocator4Bridge : public HidlIAllocator {
  public:
    Return<void> allocate(const hidl_vec<uint8_t>& descriptor, uint32_t count,
                          allocate_cb _hidl_cb) override {
        HidlBufferDescriptorInfo hidlInfo;
        if (::android::gralloc4::decodeBufferDescriptorInfo(descriptor, &hidlInfo) != ::android::OK) {
            ALOGE("decodeBufferDescriptorInfo failed (size=%zu)", descriptor.size());
            _hidl_cb(HidlError::BAD_DESCRIPTOR, 0, {});
            return Void();
        }

        auto aidlAlloc = getAidlAllocator();
        if (!aidlAlloc) {
            ALOGE("AIDL IAllocator-V2 unavailable");
            _hidl_cb(HidlError::NO_RESOURCES, 0, {});
            return Void();
        }

        AidlBufferDescriptorInfo aidlInfo;
        size_t copyLen = std::min(hidlInfo.name.size(), aidlInfo.name.size() - 1);
        memcpy(aidlInfo.name.data(), hidlInfo.name.c_str(), copyLen);
        aidlInfo.name[copyLen] = '\0';
        aidlInfo.width = static_cast<int32_t>(hidlInfo.width);
        aidlInfo.height = static_cast<int32_t>(hidlInfo.height);
        aidlInfo.layerCount = static_cast<int32_t>(hidlInfo.layerCount);
        aidlInfo.format = static_cast<AidlPixelFormat>(hidlInfo.format);
        aidlInfo.usage = static_cast<AidlBufferUsage>(hidlInfo.usage);
        aidlInfo.reservedSize = static_cast<int64_t>(hidlInfo.reservedSize);

        AidlAllocationResult result;
        auto status = aidlAlloc->allocate2(aidlInfo, static_cast<int32_t>(count), &result);
        if (!status.isOk()) {
            HidlError herr = status.getExceptionCode() == EX_SERVICE_SPECIFIC
                                     ? toHidlError(status.getServiceSpecificError())
                                     : HidlError::NO_RESOURCES;
            ALOGE("allocate2 failed: %s", status.getDescription().c_str());
            _hidl_cb(herr, 0, {});
            return Void();
        }

        std::vector<native_handle_t*> rawHandles;
        rawHandles.reserve(result.buffers.size());
        hidl_vec<hidl_handle> hidlHandles(result.buffers.size());
        for (size_t i = 0; i < result.buffers.size(); ++i) {
            native_handle_t* h = nativeHandleFromAidl(result.buffers[i]);
            if (!h) {
                for (auto* p : rawHandles) {
                    native_handle_close(p);
                    native_handle_delete(p);
                }
                _hidl_cb(HidlError::NO_RESOURCES, 0, {});
                return Void();
            }
            rawHandles.push_back(h);
            hidlHandles[i].setTo(h, false /* shouldOwn */);
        }

        _hidl_cb(HidlError::NONE, static_cast<uint32_t>(result.stride), hidlHandles);

        for (auto* p : rawHandles) {
            native_handle_close(p);
            native_handle_delete(p);
        }
        return Void();
    }

  private:
    std::shared_ptr<AidlIAllocator> getAidlAllocator() {
        std::lock_guard<std::mutex> lock(mMutex);
        if (mAidlAlloc && !AIBinder_isAlive(mAidlAlloc->asBinder().get())) {
            mAidlAlloc.reset();
        }
        if (!mAidlAlloc) {
            const std::string instance = std::string(AidlIAllocator::descriptor) + "/default";
            ndk::SpAIBinder binder(AServiceManager_waitForService(instance.c_str()));
            if (binder.get()) {
                mAidlAlloc = AidlIAllocator::fromBinder(binder);
            }
        }
        return mAidlAlloc;
    }

    std::mutex mMutex;
    std::shared_ptr<AidlIAllocator> mAidlAlloc;
};

}  // namespace

int main() {
    ABinderProcess_setThreadPoolMaxThreadCount(4);
    ABinderProcess_startThreadPool();

    ::android::hardware::configureRpcThreadpool(4, true);
    ::android::sp<HidlIAllocator> service = new Allocator4Bridge();
    if (service->registerAsService() != ::android::OK) {
        ALOGE("Failed to register HIDL IAllocator@4.0 bridge service");
        return 1;
    }
    ALOGI("Registered HIDL IAllocator@4.0 -> AIDL IAllocator-V2 bridge service");
    ::android::hardware::joinRpcThreadpool();
    return 0;
}

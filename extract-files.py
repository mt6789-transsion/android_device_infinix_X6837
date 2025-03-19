#!/usr/bin/env -S PYTHONPATH=../../../tools/extract-utils python3
#
# SPDX-FileCopyrightText: 2024 The LineageOS Project
# SPDX-License-Identifier: Apache-2.0
#

from extract_utils.fixups_blob import (
    blob_fixup,
    blob_fixups_user_type,
)

from extract_utils.fixups_lib import (
    lib_fixups,
    lib_fixups_user_type,
)

from extract_utils.main import (
    ExtractUtils,
    ExtractUtilsModule,
)

namespace_imports = [
    'device/infinix/X6837',
    'hardware/mediatek',
    'hardware/mediatek/libmtkperf_client',
]

lib_fixups: lib_fixups_user_type = {
    **lib_fixups,
}

blob_fixups: blob_fixups_user_type = {
    ('vendor/bin/hw/android.hardware.gnss-service.mediatek', 'vendor/lib64/hw/android.hardware.gnss-impl-mediatek.so'): blob_fixup()
        .replace_needed('android.hardware.gnss-V1-ndk_platform.so', 'android.hardware.gnss-V1-ndk.so'),
    'vendor/lib64/hw/mt6789/vendor.mediatek.hardware.pq_aidl-impl.so': blob_fixup()
        .replace_needed('libtinyxml2.so', 'libtinyxml2-v34.so')
        .replace_needed('android.hardware.sensors-V2-ndk.so', 'android.hardware.sensors-V3-ndk.so'),
    (
        'vendor/bin/hw/mt6789/android.hardware.graphics.allocator-V2-service-mediatek.mt6789',
        'vendor/lib64/hw/mt6789/android.hardware.graphics.allocator-V2-mediatek.so',
        'vendor/lib64/hw/mt6789/mapper.mediatek.so',
        'vendor/lib64/libcodec2_fsr.so',
        'vendor/lib64/libgpud.so',
        'vendor/lib64/vendor.mediatek.hardware.pq_aidl-V8-ndk.so',
    ): blob_fixup()
        .replace_needed('android.hardware.graphics.common-V6-ndk.so', 'android.hardware.graphics.common-V7-ndk.so'),
    (
        'vendor/lib64/libsilkybrightnesscore.so',
        'vendor/lib64/libmtkgpuserv.so',
        'vendor/lib64/libpqxmlparser.so',
        'vendor/lib64/libpqxmlflagparser.so',
    ): blob_fixup()
        .replace_needed('libtinyxml2.so', 'libtinyxml2-v34.so'),
    ('vendor/bin/mnld', 'vendor/lib64/mt6789/libaalservice.so', 'vendor/lib64/mt6789/libcam.utils.sensorprovider.so'): blob_fixup()
        .replace_needed('libsensorndkbridge.so', 'android.hardware.sensors@1.0-convert-shared.so'),
    'vendor/lib64/hw/audio.primary.mediatek.so': blob_fixup()
        .replace_needed('libtinyxml2.so', 'libtinyxml2-v34.so')
        .replace_needed('libalsautils.so', 'libalsautils-v31.so'),
    'vendor/lib64/hw/sensors.mediatek.V2.0.so': blob_fixup()
        .replace_needed('libstagefright_foundation.so', 'libstagefright_foundation-v33.so'),
    'vendor/bin/hw/android.hardware.security.keymint-service.trustonic': blob_fixup()
        .replace_needed('android.hardware.security.keymint-V1-ndk_platform.so', 'android.hardware.security.keymint-V1-ndk.so')
        .replace_needed('android.hardware.security.secureclock-V1-ndk_platform.so', 'android.hardware.security.secureclock-V1-ndk.so')
        .replace_needed('android.hardware.security.sharedsecret-V1-ndk_platform.so', 'android.hardware.security.sharedsecret-V1-ndk.so')
        .add_needed('android.hardware.security.rkp-V3-ndk.so'),
    'system/etc/init/kpoc_charger.rc': blob_fixup()
        .regex_replace('(service kpoc_charger /system/bin/kpoc_charger)', '\\1\n    user root'),
    'vendor/etc/init/android.hardware.neuralnetworks-shim-service-mtk.rc': blob_fixup()
        .regex_replace('start', 'enable'),
    'vendor/etc/init/init.thermal_core.rc': blob_fixup()
        .regex_replace('ro.vendor.mtk_thermal_2_0', 'vendor.thermal.link_ready')
        .regex_replace('    class main', '    class main\n    oneshot'),
    ('vendor/lib64/mt6789/libneuralnetworks_sl_driver_mtk_prebuilt.so', 'vendor/lib64/libstfactory-vendor.so', 'vendor/lib64/libnvram.so', 'vendor/lib/libsysenv.so', 'vendor/lib64/libsysenv.so', 'vendor/lib64/libtflite_mtk.so'): blob_fixup()
        .add_needed('libbase_shim.so'),
    'vendor/bin/hw/android.hardware.graphics.composer@3.4-service': blob_fixup()
        .sig_replace(
            '31 00 00 00 01 00 00 00 32 00 00 00 00 00 00 00 34 00 00 00 01 00 00 00',
            '31 00 00 00 01 00 00 00 33 00 00 00 00 00 00 00 34 00 00 00 01 00 00 00',
        ),
    'vendor/lib64/hw/hwcomposer.mtk_common.so': blob_fixup()
        .patchelf_version('0_17_2')
        .replace_needed('libtinyxml2.so', 'libtinyxml2-v34.so')
        .replace_needed('android.hardware.graphics.common-V6-ndk.so', 'android.hardware.graphics.common-V7-ndk.so')
        .add_needed('libprocessgroup_shim.so'),
    ('vendor/lib64/libcodec2_mtk_vdec.so', 'vendor/lib64/libcodec2_mtk_venc.so'): blob_fixup()
        .replace_needed('libformatter.so', 'libformatter_mtk.so'),
    'vendor/lib64/mt6789/libdpframework_cam.so': blob_fixup()
        .replace_needed('libaiselector.so', 'libaiselector_cam.so'),
    (
        'vendor/lib64/mt6789/libcam.feature_utils.so',
        'vendor/lib64/mt6789/libcam.iopipe.so',
        'vendor/lib64/mt6789/libdip_postproc.so',
        'vendor/lib64/mt6789/libfeature.face.so',
        'vendor/lib64/mt6789/libfeature.vsdof.hal.so',
        'vendor/lib64/mt6789/libmtkcam.featurepipe.capture.so',
        'vendor/lib64/mt6789/libmtkcam.featurepipe.depthmap.so',
        'vendor/lib64/mt6789/libmtkcam.featurepipe.streaming.so',
        'vendor/lib64/mt6789/libmtkcam.featurepipe.vsdof_util.so',
        'vendor/lib64/mt6789/libmtkcam_3rdparty.mtk.so',
        'vendor/lib64/mt6789/libmtkcam_3rdparty.so',
        'vendor/lib64/mt6789/libmtkcam_fdvt.so',
        'vendor/lib64/mt6789/libmtkcam_hwnode.so',
        'vendor/lib64/mt6789/libmtkcam_mfb.so',
        'vendor/lib64/mt6789/libmtkcam_pipelinemodel_isp.so',
    ): blob_fixup()
        .replace_needed('libdpframework.so', 'libdpframework_cam.so'),
    ('vendor/lib64/mt6789/lib3a.flash.so', 'vendor/lib64/mt6789/lib3a.ae.stat.so', 'vendor/lib64/mt6789/lib3a.sensors.flicker.so', 'vendor/lib64/mt6789/lib3a.sensors.color.so', 'vendor/lib64/mt6789/libaaa_ltm.so', 'vendor/lib64/libSQLiteModule_VER_ALL.so'): blob_fixup()
        .add_needed('liblog.so'),
    'vendor/lib64/mt6789/libmnl.so': blob_fixup()
        .add_needed('libcutils.so'),
    'vendor/lib64/mt6789/libneuralnetworks_sl_driver_mtk_prebuilt.so': blob_fixup()
        .clear_symbol_version('AHardwareBuffer_allocate')
        .clear_symbol_version('AHardwareBuffer_createFromHandle')
        .clear_symbol_version('AHardwareBuffer_describe')
        .clear_symbol_version('AHardwareBuffer_getNativeHandle')
        .clear_symbol_version('AHardwareBuffer_lock')
        .clear_symbol_version('AHardwareBuffer_release')
        .clear_symbol_version('AHardwareBuffer_unlock'),
    ('vendor/lib64/mt6789/libtranssion_bodybeauty.so', 'vendor/lib64/mt6789/libeffect_hal.so'): blob_fixup()
        .clear_symbol_version('AHardwareBuffer_allocate')
        .clear_symbol_version('AHardwareBuffer_createFromHandle')
        .clear_symbol_version('AHardwareBuffer_describe')
        .clear_symbol_version('AHardwareBuffer_getNativeHandle')
        .clear_symbol_version('AHardwareBuffer_lock')
        .clear_symbol_version('AHardwareBuffer_lockPlanes')
        .clear_symbol_version('AHardwareBuffer_release')
        .clear_symbol_version('AHardwareBuffer_unlock'),
    'vendor/bin/hw/mtkfusionrild': blob_fixup()
        .add_needed('libutils-v31.so'),
    'vendor/lib64/mt6789/libmorpho_video_stabilizer.so': blob_fixup()
        .add_needed('libutils-v31.so'),
    ('vendor/lib64/hw/mt6789/vendor.mediatek.hardware.camera.isphal@1.0-impl.so', 'vendor/lib64/hw/mt6789/vendor.mediatek.hardware.camera.isphal@1.1-impl.so'): blob_fixup()
        .replace_needed('libhidlbase.so', 'libhidlbase-v31.so')
        .replace_needed('libbinder.so', 'libbinder-v31.so')
        .replace_needed('libutils.so', 'libutils-v31.so'),
    'vendor/bin/hw/mt6789/camerahalserver': blob_fixup()
        .replace_needed('libhidlbase.so', 'libhidlbase-v31.so')
        .replace_needed('libbinder.so', 'libbinder-v31.so')
        .replace_needed('libutils.so', 'libutils-v31.so'),
    'vendor/lib64/hw/mt6789/android.hardware.camera.provider@2.6-impl-mediatek.so': blob_fixup()
        .replace_needed('libhidlbase.so', 'libhidlbase-v31.so')
        .replace_needed('libbinder.so', 'libbinder-v31.so')
        .replace_needed('libutils.so', 'libutils-v31.so')
        .add_needed('libcamera_metadata_shim.so'),
    'vendor/lib64/libvendor.goodix.hardware.biometrics.fingerprint@2.1.so': blob_fixup()
        .replace_needed('libhidlbase.so', 'libhidlbase-v31.so'),
    'vendor/lib64/librt_extamp_intf.so': blob_fixup()
        .replace_needed('libtinyxml2.so', 'libtinyxml2-v34.so')
}  # fmt: skip

module = ExtractUtilsModule(
    'X6837',
    'infinix',
    blob_fixups=blob_fixups,
    lib_fixups=lib_fixups,
    namespace_imports=namespace_imports,
)

if __name__ == '__main__':
    utils = ExtractUtils.device(module)
    utils.run()

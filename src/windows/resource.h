#ifndef LCDN_SRC_WINDOWS_RESOURCE_H_
#define LCDN_SRC_WINDOWS_RESOURCE_H_

// Resource IDs, shared by app.rc and the code. Plain macros: the resource
// compiler only understands the preprocessor.
#define LCDN_IDI_APP 101

// resources/fonts/noto-cjk.bin: Chinese and Japanese characters as bitmaps.
#define LCDN_IDR_CJK_FONT 301

// The OBS connection dialog and its controls.
#define LCDN_IDD_OBS 201
#define LCDN_IDC_OBS_ENABLED 1001
#define LCDN_IDC_OBS_HOST 1002
#define LCDN_IDC_OBS_PORT 1003
#define LCDN_IDC_OBS_PASSWORD 1004
#define LCDN_IDC_OBS_FORGET 1005

#endif  // LCDN_SRC_WINDOWS_RESOURCE_H_

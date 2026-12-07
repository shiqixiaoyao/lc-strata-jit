#import <Foundation/Foundation.h>
// 导出给 LiveProcess 扩展用：宿主进程以 RTLD_GLOBAL 打开 LiveContainerShared。
__attribute__((visibility("default")))
void StrataStartProcessMemoryDiagnostics(NSString *group, NSString *guestName, NSString *executionMode);

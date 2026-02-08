#pragma once
#if defined(MPLUG_RTSAN_STANDALONE)
  #include <rtsan_standalone/rtsan_standalone.h>
  #define MPLUG_RTSAN_INIT() __rtsan::Initialize()
  #define MPLUG_RTSAN_SCOPED_REALTIME() __rtsan::ScopedSanitizeRealtime mplugRtsanScope
#else
  #define MPLUG_RTSAN_INIT() ((void)0)
  #define MPLUG_RTSAN_SCOPED_REALTIME() ((void)0)
#endif

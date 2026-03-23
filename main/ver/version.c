#include "version.h"



#define STRINGIFY(x) #x
#define VERSION_STRING(major, minor, patch) \
    STRINGIFY(major) "." STRINGIFY(minor) "." STRINGIFY(patch)

static const char* firmware_version = VERSION_STRING(VER_FW_VERSION_MAJOR, 
                                                     VER_FW_VERSION_MINOR, 
                                                     VER_FW_VERSION_PATCH);

const char* get_firmware_version(void) {
    return firmware_version;
}


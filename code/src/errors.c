#include "errors.h"

const char *rst_strerror(int code)
{
    switch (code) {
    case RST_OK:
        return "ok";
    case RST_INVALID_PARAMETER:
        return "invalid parameter";
    case RST_FILE_NOT_FOUND:
        return "file not found";
    case RST_MALFORMED_FILE:
        return "malformed file";
    case RST_INVALID_ORDER:
        return "invalid order";
    case RST_RESOURCE_UNAVAILABLE:
        return "resource unavailable";
    case RST_ALLOC_FAILURE:
        return "allocation failure";
    case RST_SYSTEM_ERROR:
        return "system error";
    default:
        return "unknown error";
    }
}

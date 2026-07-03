#ifndef RST_ERRORS_H
#define RST_ERRORS_H

enum rst_error {
    RST_OK = 0,
    RST_INVALID_PARAMETER = 1,
    RST_FILE_NOT_FOUND = 2,
    RST_MALFORMED_FILE = 3,
    RST_INVALID_ORDER = 4,
    RST_RESOURCE_UNAVAILABLE = 5,
    RST_ALLOC_FAILURE = 6,
    RST_SYSTEM_ERROR = 7
};

const char *rst_strerror(int code);

#endif

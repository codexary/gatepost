#include "curl_failure_reason.h"

const char *gate_curl_failure_reason(CURLcode result, long status) {
    switch (result) {
    case CURLE_OK:
        return status == 200 || status == 304 ? "install" : "http";
    case CURLE_OPERATION_TIMEDOUT:
        return "timeout";
    case CURLE_COULDNT_CONNECT:
    case CURLE_COULDNT_RESOLVE_HOST:
        return "connect";
    case CURLE_PEER_FAILED_VERIFICATION:
        return "tls_certificate";
    case CURLE_SSL_CONNECT_ERROR:
        return "tls_handshake";
    case CURLE_SSL_CERTPROBLEM:
    case CURLE_SSL_CACERT_BADFILE:
        return "tls_config";
    case CURLE_RECV_ERROR:
    case CURLE_SEND_ERROR:
    case CURLE_GOT_NOTHING:
        return "connection";
    default:
        return "other";
    }
}

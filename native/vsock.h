// vsock.h - the sockets' calls that CE's stack may fault in: wspm.dll read a bad address inside connect and recv and
// took the whole program with it (VestaAuto, BoomboxCE on the desk unit 2026-12-30). Here such a fault is a failed
// call, WSAECONNABORTED: the caller closes the socket and tries again, as after any broken connection.
// Include after winsock2.h and windows.h.
#ifndef VSOCK_H
#define VSOCK_H

inline int VSockFault()
{
    WSASetLastError(WSAECONNABORTED);
    return SOCKET_ERROR;
}

inline int VSockConnect(SOCKET s, const sockaddr* to, int len)
{
    __try {
        return connect(s, to, len);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return VSockFault();
    }
}

inline int VSockRecv(SOCKET s, char* buf, int len)
{
    __try {
        return recv(s, buf, len, 0);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return VSockFault();
    }
}

inline int VSockSend(SOCKET s, const char* buf, int len)
{
    __try {
        return send(s, buf, len, 0);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return VSockFault();
    }
}

inline int VSockSelect(fd_set* rd, fd_set* wr, fd_set* err, const timeval* tv)
{
    __try {
        return select(0, rd, wr, err, tv);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return VSockFault();
    }
}

inline hostent* VSockHost(const char* name)   // gethostbyname; NULL - no address
{
    __try {
        return gethostbyname(name);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        VSockFault();
        return NULL;
    }
}

#endif

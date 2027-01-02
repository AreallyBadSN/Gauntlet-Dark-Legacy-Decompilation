#include "game/movie/movienew.h"

MovieRingBuffer::MovieRingBuffer() {
    size = 0;
    buffer = NULL;
    readPos = 0;
    writePos = 0;
}

MovieRingBuffer::~MovieRingBuffer() {
    delete[] buffer;
}

void MovieRingBuffer::Init(int bytes) {
    delete[] buffer;
    buffer = NULL;
    size = bytes;
    buffer = new u8[size];
    readPos = 0;
    writePos = 0;
}

int MovieRingBuffer::Used() {
    int write = writePos;
    int read = readPos;

    if (write >= read) {
        return write - read;
    }
    return size + (write - read);
}

u8 MovieRingBuffer::Write(u8* src, int length) {
    int chunk;

    if (length > size - Used() - 1) {
        return 0;
    }
    chunk = size - writePos;
    if (chunk > length) {
        chunk = length;
    }
    memcpy(buffer + writePos, src, chunk);
    src += chunk;
    length -= chunk;
    writePos += chunk;
    if (writePos == size) {
        writePos = 0;
    }
    if (length != 0) {
        memcpy(buffer, src, length);
        writePos += length;
    }
    return 1;
}

u8 MovieRingBuffer::Read(u8* dst, int length, u8 consume) {
    int chunk;

    if (length > Used()) {
        return 0;
    }
    if (consume) {
        chunk = size - readPos;
        if (chunk > length) {
            chunk = length;
        }
        memcpy(dst, buffer + readPos, chunk);
        dst += chunk;
        length -= chunk;
        readPos += chunk;
        if (readPos == size) {
            readPos = 0;
        }
        if (length != 0) {
            memcpy(dst, buffer, length);
            readPos += length;
        }
    } else {
        chunk = size - readPos;
        if (chunk > length) {
            chunk = length;
        }
        memcpy(dst, buffer + readPos, chunk);
        length -= chunk;
        dst += chunk;
        if (length != 0) {
            memcpy(dst, buffer, length);
        }
    }
    return 1;
}

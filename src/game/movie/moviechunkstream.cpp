#include "game/movie/movienew.h"

extern "C" {
extern int sceLseek(int fd, int offset, int whence);
extern int sceRead(int fd, void* data, int length);
}

MovieChunkStream::MovieChunkStream() {
    rawStaging = NULL;
    stagingBuffer = NULL;
    rawBuffer = NULL;
    buffer = NULL;
    bufferSize = 0;
    highWater = 0;
    writePos = 0;
    _20 = 0;
    _24 = 0;
    freeListHead = NULL;
    nodePool = NULL;
    activeNode = NULL;
}

MovieChunkStream::~MovieChunkStream() {
    Free();
}

/* Release everything. */
inline void MovieChunkStream::Free() {
    delete[] rawBuffer;
    rawBuffer = NULL;
    buffer = NULL;
    delete[] rawStaging;
    rawStaging = NULL;
    stagingBuffer = NULL;
    delete[] nodePool;
    bufferSize = 0;
    highWater = 0;
    writePos = 0;
    _20 = 0;
    _24 = 0;
    freeListHead = NULL;
    activeNode = NULL;
    nodePool = NULL;
}

/* The same again. The file itself belongs to the player. */
void MovieChunkStream::Close(s32 fd) {
    delete[] rawBuffer;
    rawBuffer = NULL;
    buffer = NULL;
    delete[] rawStaging;
    rawStaging = NULL;
    stagingBuffer = NULL;
    delete[] nodePool;
    bufferSize = 0;
    highWater = 0;
    writePos = 0;
    _20 = 0;
    _24 = 0;
    freeListHead = NULL;
    activeNode = NULL;
    nodePool = NULL;
}

u8 MovieChunkStream::Init(u32 size, u8 hasAudio) {
    int i;

    Free();
    if (hasAudio) {
        audio.Init(0x40000);
    }
    bufferSize = size & ~0x7FF;
    rawBuffer = new u8[bufferSize + 32];
    rawStaging = new u8[0x10020];
    buffer = (u8*)(((u32)rawBuffer + 32) & ~31);
    stagingBuffer = (u8*)(((u32)rawStaging + 32) & ~31);
    nodePool = new MovieChunkNode[256];
    freeListHead = nodePool;
    for (i = 0; i < 255; i++) {
        nodePool[i].next = &nodePool[i + 1];
    }
    nodePool[i].next = NULL;
    return buffer != NULL;
}

/* Start reading at the first chunk of the file. */
void MovieChunkStream::Open(s32 fd, u32 offset) {
    fileSize = sceLseek(fd, 0, 2);
    sceLseek(fd, offset, 0);
    filePos = offset;
    pendingLength = (bufferSize - 0x2000) & ~0x7FF;
    sceRead(fd, buffer, pendingLength);
    activeNode = freeListHead;
    freeListHead = freeListHead->next;
    activeNode->next = NULL;
    activeNode->dataOffset = 0;
    activeNode->totalSize = ReadF32LE(buffer + 4) + 8;
    activeNode->totalSize += activeNode->totalSize & 1;
    activeNode->videoData = NULL;
    activeNode->audioData = NULL;
    activeNode->junkSize = 0;
    videoFrameCount = 0;
    _4C = 0;
}

/* Take in what was read last time, cut it into chunks and read the next part.
 * `length` is in memory in the original, so something took its address;
 * `wanted` is our guess at that. */
void MovieChunkStream::Read(s32 fd, u32 length) {
    u32 available;
    u32 chunkOffset;
    u32 chunkSize;
    u32 chunkEnd;
    u32 offset;
    u32 tag;
    u8* chunk;
    MovieChunkNode* node;
    MovieChunkNode* next;
    u32* wanted = &length;

    if (pendingLength != 0 || writePos > bufferSize - 0x800) {
        if (pendingLength <= 0x10000) {
            memcpy(buffer + writePos, stagingBuffer, pendingLength);
        }
        filePos += pendingLength;
        writePos += pendingLength;
        pendingLength = 0;

        for (;;) {
            node = LastNode();
            chunkOffset = node->dataOffset;
            chunkEnd = node->End();
            if (chunkEnd >= bufferSize - 0x800) {
                available = writePos - chunkOffset;
                if (available != 0) {
                    if (highWater > writePos || highWater <= available) {
                        return;
                    }
                    memcpy(buffer, buffer + chunkOffset, available);
                    writePos = available;
                    node->dataOffset = 0;
                    break;
                }
            }

            if (writePos > highWater) {
                if (chunkEnd >= writePos - 8) {
                    break;
                }
            } else if (chunkOffset < writePos - 8) {
                if (chunkEnd >= writePos - 8) {
                    break;
                }
            }

            node->junkSize = 0;
            node->videoSize = 0;
            node->audioSize = 0;
            offset = 0;
            do {
                chunk = ChunkData(node, offset);
                tag = ReadF32LE(chunk);
                chunkSize = ReadF32LE(chunk + 4);
                if (tag == 0x5453494c) { /* LIST */
                    offset += 12;
                } else {
                    offset += chunkSize + 8;
                    switch (tag) {
                    case 0x62773130: /* 01wb */
                        node->audioData = chunk + 8;
                        node->audioSize = chunkSize;
                        node->audioByteOffset = audioBytesProduced;
                        audioBytesProduced += chunkSize;
                        audio.Write(chunk + 8, chunkSize);
                        break;
                    case 0x4b4e554a: /* JUNK */
                        node->junkSize = chunkSize;
                        break;
                    case 0x62643030: /* 00db */
                    case 0x63643030: /* 00dc */
                        node->videoData = chunk + 8;
                        node->videoSize = chunkSize;
                        node->videoFrameIndex = videoFrameCount;
                        videoFrameCount++;
                        break;
                    }
                    offset = (offset + 1) & ~1;
                }
            } while (offset < node->totalSize);

            if (filePos == fileSize || videoFrameCount == videoFrameLimit) {
                break;
            }
            if (node->End() + 8 > writePos) {
                break;
            }
            if (node->End() >= bufferSize) {
                tag = ReadF32LE(buffer);
            } else {
                tag = ReadF32LE(buffer + node->dataOffset + node->totalSize);
            }
            switch (tag) {
            case 0x62643030:
            case 0x63643030:
            case 0x5453494c:
            case 0x4b4e554a:
            case 0x62773130:
                break;
            default:
                videoFrameCount = videoFrameLimit;
                return;
            }

            if (node->End() + 4 >= bufferSize) {
                chunkSize = ReadF32LE(buffer);
            } else {
                chunkSize = ReadF32LE(buffer + node->dataOffset + node->totalSize + 4);
            }
            chunkSize += chunkSize & 1;
            node->next = freeListHead;
            freeListHead = freeListHead->next;
            next = node->next;
            next->next = NULL;
            next->dataOffset = chunkEnd;
            next->totalSize = chunkSize + 8;
            next->videoData = NULL;
            next->audioData = NULL;
            next->junkSize = 0;
            next->videoSize = 0;
            next->audioSize = 0;
        }
    }

    *wanted = (*wanted + 0x7ff) & ~0x7ff;
    if (writePos >= highWater) {
        if (highWater != 0) {
            available = bufferSize - writePos;
        } else {
            available = bufferSize - writePos - 0x800;
        }
    } else {
        available = highWater - writePos - 0x800;
    }
    if ((s32)available < (s32)length) {
        length = available;
    }
    if ((s32)length > (s32)(fileSize - filePos)) {
        length = fileSize - filePos;
    }
    if ((s32)length < 0) {
        length = 0;
    }
    length &= ~0x7ff;
    if ((s32)length > 0 && videoFrameCount < videoFrameLimit) {
        sceRead(fd, stagingBuffer, length);
        pendingLength = length;
    }
}

/* The oldest chunk, or NULL while it is not complete. */
MovieChunkNode* MovieChunkStream::GetChunk() {
    MovieChunkNode* node = activeNode;

    if (node == NULL || (node->videoData == NULL && node->audioData == NULL && node->junkSize == 0)) {
        return NULL;
    }
    if (node->next == NULL && filePos != fileSize) {
        return NULL;
    }
    return node;
}

u8 MovieChunkStream::ReadAudio(u8* dst, u32 offset, u32 length) {
    int used = audio.Used();
    int wanted = length;

    if (used < wanted) {
        memset(dst, 0, length);
        return 0;
    }
    _4C = 1;
    audio.Read(dst, length, _4C);
    return 1;
}

void MovieChunkStream::ReleaseChunk() {
    MovieChunkNode* node = activeNode;
    MovieChunkNode* next;

    activeNode = node->next;
    highWater = node->dataOffset + node->totalSize;
    node->next = freeListHead;
    freeListHead = node;
    next = activeNode;
    if (next != NULL && highWater + next->totalSize >= bufferSize) {
        highWater = 0;
    }
}

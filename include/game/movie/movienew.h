#ifndef GAME_MOVIE_MOVIENEW_H
#define GAME_MOVIE_MOVIENEW_H

#include "game/movie/movie.h"

/* The memory operators of the movie files. The game counts the open blocks and
 * resets the high heap when the last one is released. */
inline void* operator new(unsigned long size) {
    void* p;

    gMovieAllocCount++;
    p = AllocHiMem(size);
    return p;
}

inline void* operator new[](unsigned long size) {
    void* p;

    gMovieAllocCount++;
    p = AllocHiMem(size);
    return p;
}

inline void operator delete(void* p) throw() {
    if (p != NULL) {
        gMovieAllocCount--;
        if (gMovieAllocCount == 0) {
            ResetAllocTot();
        }
    }
}

inline void operator delete[](void* p) throw() {
    if (p != NULL) {
        gMovieAllocCount--;
        if (gMovieAllocCount == 0) {
            ResetAllocTot();
        }
    }
}

#endif

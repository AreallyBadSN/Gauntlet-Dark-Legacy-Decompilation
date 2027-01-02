#ifndef GAME_DCS_H
#define GAME_DCS_H

#include "types.h"

void dcsChannelPlay(s32 value);
s32 VoiceStop(u32 channels);
s32 VoicePan(u32 channels, s16 pan);
s32 VoiceVolume(s32 channels, s32 volume);
void BankQueryMem(s32* high, s32* current, s32* low);
s32 BankInfo(s32 bank, s32* handle, s32* size);
s32 BankPlay(u32 sample, s32 volumePan, s32 priority);
s32 BankUnloadAll(void);
void BankUnloadTop(void);
s32 BankUnload(s32 bank);
s32 BankLoad(void* bank, s32 mode);
void BankCancelLoad(void);
s32 BankInit(void* bank);
void dcsVoiceSetMaster(s32 channel, s32 left, s32 right);
void SetChannelVolume(s32 channel);
s32 voiceInUse(s32 channel);
s32 voiceFind(s32 priority);
s32 voicePlayNextSample(s32 channel);
s32 samplePlayOnVoice(s32 channel);
void bankPoll(void);

void dcsAramReadTop(void* destination, u32 length);
void dcsAramWriteTop(void* source, u32 length);
void dcsAramWrite(void* source, u32 aramDestination, u32 length);
void dcsAramRead(u32 aramSource, void* destination, u32 length);

#endif

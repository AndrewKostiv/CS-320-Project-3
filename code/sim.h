#pragma once
#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef struct Flags
{
    int value;
    int operand2;
    int operand1;
    int Rt;
    int Rd;
    bool Reg2Loc;
    bool ALUSrc;
    int Op;
    bool MemRead;
    bool MemWrite;
    bool Mem2Reg;
    bool PCSrc;
    bool RegWrite;
    bool Branch;
    int BranchType;
    int BranchAddress;
    bool Mov;
    int CountId;
    bool Exit;
    unsigned int MachineAddress;
} Flags_t;

typedef struct BufferRegisters
{
    Flags_t currentData;
    Flags_t nextData;
} BufferRegisters_t;

void pulse();
void fetch();
void decode();
void exec1();
void exec2();
void memory();
void writeBack();
void putMachineCodeIntoMemory(char **argv);
// void squashBufferRegisters();
void clearBuffers(BufferRegisters_t *buffers[], int count);
void clearFlags(Flags_t *src);
bool checkDataHazerd(bool usingRm, int Rm, bool usingRn, int Rn);
void initialize();
void printReport();
void printDebugInfo();
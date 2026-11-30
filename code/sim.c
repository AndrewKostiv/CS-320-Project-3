#include "sim.h"

BufferRegisters_t pc = {0, 0};
BufferRegisters_t if_dr;
BufferRegisters_t dr_ex;
BufferRegisters_t ex1_ex2;
BufferRegisters_t ex2_mem;
BufferRegisters_t mem_wb;

const int ALU_OP_NOP = 0x0000;
const int ALU_OP_ADD = 0x0001;
const int ALU_OP_SUB = 0x0010;
const int ALU_OP_MUL = 0x0011;
const int ALU_OP_DIV = 0x0100;

const int BRANCH_TYPE_B = 0;
const int BRANCH_TYPE_CBZ = 1;
const int BRANCH_TYPE_CBNZ = 2;
const int BRANCH_TYPE_CBNEG = 3;

const int COUNT_ID_NOP = 0;
const int COUNT_ID_ADD = 1;
const int COUNT_ID_SUB = 2;
const int COUNT_ID_MUL = 3;
const int COUNT_ID_DIV = 4;
const int COUNT_ID_LD = 5;
const int COUNT_ID_ST = 6;
const int COUNT_ID_EXIT = 7;
const int COUNT_ID_MOV = 8;
const int COUNT_ID_B = 9;
const int COUNT_ID_CBZ = 10;
const int COUNT_ID_CBNZ = 11;
const int COUNT_ID_CBNEG = 12;

const int MEMORY_STEP = 4;
int mainMemory[0x2000] = {0};
int register_file[32] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
int cycle_count = 0;
int total_instructions = 0;
bool stall = false;
bool exit_program = false;
int instructionCounts[13] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
char *instructionCountsLabel[13] = {"NOP", "ADD,", "SUB", "MUL", "DIV", "LD", "ST", "EXIT", "MOV", "B", "CBZ", "CBNZ", "CBNEG"};

void pulse()
{
	BufferRegisters_t bufferRegs[] = {&pc, &if_dr, &dr_ex, &ex1_ex2, &ex2_mem, &mem_wb};

	for (int i = 0; i < 5; i++)
		bufferRegs[i].currentData = bufferRegs[i].nextData;
}

void fetch()
{
	// Fetch instruction at pc
	int instruction = mainMemory[pc.currentData.value];
	if_dr.nextData.value = instruction;

	// Increment pc by MEMORY_STEP if not stalled
	if (stall)
	{
		// preserve values when stalled
		pc.nextData.value = pc.currentData.value;
		if_dr.nextData.value = if_dr.currentData.value;
	}
	else
	{
		pc.nextData.value = pc.currentData.value + MEMORY_STEP; // increment pc
		if_dr.nextData.MachineAddress = pc.currentData.value;	// Record memory step for debugging
	}
}

void decode()
{
	// Parce code into main segments
	int code = if_dr.currentData.value;
	int op = (code & 0xff000000) >> (4 * 6);
	int b1 = (code & 0x00ff0000) >> (4 * 4);
	int b2 = (code & 0x0000ff00) >> (4 * 2);
	int b3 = (code & 0x000000ff);

	// Hazerd detection data
	bool usingRm = false;
	bool usingRn = false;

	// R format
	if (op <= 0x09 && ((op % 2) == 0))
	{
		clearFlags(&dr_ex.nextData);
		dr_ex.nextData.RegWrite = 1;
		dr_ex.nextData.Rd = b1;
		dr_ex.nextData.operand1 = register_file[b2];
		dr_ex.nextData.operand2 = register_file[b3];
		usingRm = true;
		usingRn = true;

		switch (op)
		{
		case 0x02:
			dr_ex.nextData.Op = ALU_OP_ADD;
			dr_ex.nextData.CountId = COUNT_ID_ADD;
			break;
		case 0x04:
			dr_ex.nextData.Op = ALU_OP_SUB;
			dr_ex.nextData.CountId = COUNT_ID_SUB;
			break;
		case 0x06:
			dr_ex.nextData.Op = ALU_OP_MUL;
			dr_ex.nextData.CountId = COUNT_ID_MUL;
			break;
		case 0x08:
			dr_ex.nextData.Op = ALU_OP_DIV;
			dr_ex.nextData.CountId = COUNT_ID_DIV;
			break;
		default:
			dr_ex.nextData.Op = ALU_OP_NOP;
			break;
		}
	}

	// I format
	if (op <= 0x09 && ((op % 2) == 1))
	{
		clearFlags(&dr_ex.nextData);
		dr_ex.nextData.ALUSrc = 1;
		dr_ex.nextData.RegWrite = 1;
		dr_ex.nextData.Rd = b1;
		dr_ex.nextData.operand1 = register_file[b2];
		dr_ex.nextData.operand2 = b3;
		usingRn = true;

		switch (op)
		{
		case 0x03:
			dr_ex.nextData.Op = ALU_OP_ADD;
			dr_ex.nextData.CountId = COUNT_ID_ADD;
			break;
		case 0x05:
			dr_ex.nextData.Op = ALU_OP_SUB;
			dr_ex.nextData.CountId = COUNT_ID_SUB;
			break;
		case 0x07:
			dr_ex.nextData.Op = ALU_OP_MUL;
			dr_ex.nextData.CountId = COUNT_ID_MUL;
			break;
		case 0x09:
			dr_ex.nextData.Op = ALU_OP_DIV;
			dr_ex.nextData.CountId = COUNT_ID_DIV;
			break;
		default:
			dr_ex.nextData.Op = ALU_OP_NOP;
			break;
		}
	}

	// Load (D)
	if ((op == 0x0B))
	{
		clearFlags(&dr_ex.nextData);
		dr_ex.nextData.ALUSrc = 1;
		dr_ex.nextData.Op = ALU_OP_ADD;
		dr_ex.nextData.MemRead = 1;
		dr_ex.nextData.Mem2Reg = 1;
		dr_ex.nextData.RegWrite = 1;
		dr_ex.nextData.Rd = b1;
		dr_ex.nextData.operand1 = register_file[b2];
		dr_ex.nextData.operand2 = b3;
		dr_ex.nextData.CountId = COUNT_ID_LD;
		usingRn = true;
	}

	// Store (D)
	if (op == 0x0D)
	{
		clearFlags(&dr_ex.nextData);
		dr_ex.nextData.Reg2Loc = 1;
		dr_ex.nextData.ALUSrc = 1;
		dr_ex.nextData.Op = ALU_OP_ADD;
		dr_ex.nextData.MemWrite = 1;
		dr_ex.nextData.Mem2Reg = 1;
		dr_ex.nextData.Rt = register_file[b1];
		dr_ex.nextData.operand1 = register_file[b2];
		dr_ex.nextData.operand2 = b3;
		dr_ex.nextData.CountId = COUNT_ID_ST;
	}

	// Branch (B/CB)
	if ((op >= 0x13) && (op <= 0x19))
	{
		clearFlags(&dr_ex.nextData);
		dr_ex.nextData.ALUSrc = 1;
		dr_ex.nextData.Op = ALU_OP_ADD;
		dr_ex.nextData.PCSrc = 1;
		dr_ex.nextData.Branch = 1;
		dr_ex.nextData.Rt = register_file[b1];
		dr_ex.nextData.operand2 = b2 << (4 * 2) | b3;

		switch (op)
		{
		case 0x13:
			dr_ex.currentData.BranchType = BRANCH_TYPE_B;
			dr_ex.currentData.CountId = COUNT_ID_B;
			break;
		case 0x15:
			dr_ex.currentData.BranchType = BRANCH_TYPE_CBZ;
			dr_ex.currentData.CountId = COUNT_ID_CBZ;
			break;
		case 0x17:
			dr_ex.currentData.BranchType = BRANCH_TYPE_CBNZ;
			dr_ex.currentData.CountId = COUNT_ID_CBNZ;
			break;
		case 0x19:
			dr_ex.currentData.BranchType = BRANCH_TYPE_CBNEG;
			dr_ex.currentData.CountId = COUNT_ID_CBNEG;
			break;
		default:
			printf("ERROR: Branch with no branch type");
			break;
		}
	}

	// Mov (IW)
	if (op == 0x11)
	{
		clearFlags(&dr_ex.nextData);
		dr_ex.nextData.Op = ALU_OP_NOP; // TODO: Fix this
		dr_ex.nextData.MemWrite = 1;
		dr_ex.nextData.RegWrite = 1;
		dr_ex.nextData.Rd = b1;
		dr_ex.nextData.operand2 = b2 << (4 * 2) | b3;
		dr_ex.nextData.Mov = 1;
		dr_ex.nextData.CountId = COUNT_ID_MOV;
	}

	// NOP
	if (op == 0x00)
	{
		clearFlags(&dr_ex.nextData);
		dr_ex.nextData.Op = ALU_OP_NOP;
		dr_ex.nextData.CountId = COUNT_ID_NOP;
	}

	// EXIT
	if (op == 0x0E)
	{
		clearFlags(&dr_ex.nextData);
		dr_ex.nextData.Exit = 1;
		dr_ex.nextData.CountId = COUNT_ID_EXIT;
	}

	// Data hazerd detection

	if (checkDataHazerd(usingRm, if_dr.currentData.operand2, usingRn, if_dr.currentData.operand1))
	{
		stall = true;
		clearFlags(&dr_ex.nextData);
	}

	// Pass down memory step for debugging
	dr_ex.nextData.MachineAddress = if_dr.currentData.MachineAddress;
}

void exec1()
{

	ex1_ex2.nextData = dr_ex.currentData;
	exec1Stage.machineAddress = dr_ex.currentData.MachineAddress;
	ex1_ex2.nextData.MachineAddress = dr_ex.currentData.MachineAddress;

	if (dr_ex.currentData.Mov)
		ex1_ex2.nextData.Rd = dr_ex.currentData.operand2;

	if (dr_ex.currentData.Branch)
		ex1_ex2.nextData.BranchAddress = pc.currentVal = pc.currentVal + (MEMORY_STEP * dr_ex.currentData.operand2);

	if (dr_ex.currentData.Op == ALU_OP_ADD)
		ex1_ex2.nextData.value = dr_ex.currentData.operand1 + dr_ex.currentData.operand2;

	if (dr_ex.currentData.Op == ALU_OP_SUB)
		ex1_ex2.nextData.value = dr_ex.currentData.operand1 - dr_ex.currentData.operand2;
}

void exec2()
{
	ex2_mem.nextData = ex1_ex2.currentData;
	exec2Stage.machineAddress = ex1_ex2.currentData.MachineAddress;
	ex2_mem.nextData.MachineAddress = ex1_ex2.currentData.MachineAddress;

	// Handle Branches
	if (ex1_ex2.currentData.Branch)
	{
		if ((ex1_ex2.currentData.BranchType == BRANCH_TYPE_B) ||
			(ex1_ex2.currentData.BranchType == BRANCH_TYPE_CBZ && ex1_ex2.currentData.Rt == 0) ||
			(ex1_ex2.currentData.BranchType == BRANCH_TYPE_CBNZ && ex1_ex2.currentData.Rt != 0) ||
			(ex1_ex2.currentData.BranchType == BRANCH_TYPE_CBNEG && ex1_ex2.currentData.Rt < 0))
		{
			squashBufferRegisters();
			pc.nextVal = dr_ex.currentData.BranchAddress;
		}
		else
			printf("ERROR: Branch condition code without proper branch type");
	}

	// Handle MUL
	if (ex1_ex2.currentData.Op == ALU_OP_MUL)
		ex2_mem.nextData.value = ex1_ex2.currentData.operand1 * ex1_ex2.currentData.operand2;

	// Handle DIV
	if (ex1_ex2.currentData.Op == ALU_OP_DIV)
		ex2_mem.nextData.value = ex1_ex2.currentData.operand1 / ex1_ex2.currentData.operand2;
}

void memory()
{
	mem_wb.nextData = ex2_mem.currentData;

	memoryStage.machineAddress = ex2_mem.currentData.MachineAddress;
	mem_wb.nextData.MachineAddress = ex2_mem.currentData.MachineAddress;

	if (ex2_mem.currentData.MemWrite)
		mainMemory[ex2_mem.currentData.value] = ex2_mem.currentData.Rt;
	if (ex2_mem.currentData.MemRead)
		mem_wb.currentData.Rd = mainMemory[ex2_mem.currentData.value];
}

void writeBack()
{
	writeBackStage.machineAddress = mem_wb.currentData.MachineAddress;

	instructionCounts[mem_wb.currentData.CountId] += 1;

	if (mem_wb.currentData.RegWrite)
		register_file[mem_wb.currentData.Rd] = mem_wb.currentData.value;

	if (mem_wb.currentData.Exit)
		exit_program = true;

	if (mem_wb.currentData.CountId != COUNT_ID_NOP)
		total_instructions++;
}

void putMachineCodeIntoMemory(char **argv)
{
	FILE *fptr;
	fptr = fopen(argv[1], "r");

	while (!feof(fptr))
	{
		int address;
		int value;
		fscanf(fptr, "%x %x", &address, &value);
		mainMemory[address / MEMORY_STEP] = value;
	}
	fclose(fptr);
}

void squashBufferRegisters()
{
	clearFlags(&if_dr.currentData);
	clearFlags(&if_dr.nextData);
	clearFlags(&dr_ex.currentData);
	clearFlags(&dr_ex.nextData);
	clearFlags(&ex1_ex2.currentData);
	clearFlags(&ex1_ex2.currentData);
	clearFlags(&ex1_ex2.nextData);
}

void clearFlags(Flags_t *src)
{
	src->value = 0;
	src->value = 0;
	src->operand2 = 0;
	src->operand1 = 0;
	src->Rt = 0;
	src->Rd = 0;
	src->Reg2Loc = 0;
	src->ALUSrc = 0;
	src->Op = 0;
	src->MemRead = 0;
	src->MemWrite = 0;
	src->Mem2Reg = 0;
	src->PCSrc = 0;
	src->RegWrite = 0;
	src->Branch = 0;
	src->BranchType = 0;
	src->Mov = 0;
	src->CountId = 0;
	src->Exit = 0;
	src->MachineAddress = 0xffffffff;
}

bool checkDataHazerd(bool usingRm, int Rm, bool usingRn, int Rn)
{
	if ((usingRm) &&
			(dr_ex.currentData.RegWrite && Rm == dr_ex.currentData.Rd) ||
		(ex2_mem.currentData.RegWrite && Rm == ex2_mem.currentData.Rd))
	{
		return true;
	}
	if ((usingRn) &&
			(dr_ex.currentData.RegWrite && Rn == dr_ex.currentData.Rd) ||
		(ex2_mem.currentData.RegWrite && Rn == ex2_mem.currentData.Rd))
	{
		return true;
	}
	return false;
}

/*------------------------------------------------------------------------
	Main Function Definition
------------------------------------------------------------------------*/
int main(int argc, char **argv)
{
	// TODO: Code your simulator here
	// copy the input file to a vector
	putMachineCodeIntoMemory(argv);

	clearFlags(&if_dr.currentData);
	clearFlags(&if_dr.nextData);
	clearFlags(&dr_ex.currentData);
	clearFlags(&dr_ex.nextData);
	clearFlags(&ex1_ex2.currentData);
	clearFlags(&ex1_ex2.nextData);
	clearFlags(&ex2_mem.currentData);
	clearFlags(&ex2_mem.nextData);
	clearFlags(&mem_wb.currentData);
	clearFlags(&mem_wb.nextData);

	fetchStage.machineAddress = 0xffffffff;
	decodeStage.machineAddress = 0xffffffff;
	exec1Stage.machineAddress = 0xffffffff;
	exec2Stage.machineAddress = 0xffffffff;
	memoryStage.machineAddress = 0xffffffff;
	writeBackStage.machineAddress = 0xffffffff;

	printf("== cycle |    fetch |   decode |  exec1   |  exec2   |   memory | writeBack|\n");
	printf("== ------+----------+----------+----------+----------+----------+----------|\n");

	while (!exit_program)
	{
		fetch();
		decode();
		exec1();
		exec2();
		memory();
		writeBack();
		pulse();
		printf("== %5x | %8x | %8x | %8x | %8x | %8x | %8x |\n", cycle_count, fetchStage.machineAddress, decodeStage.machineAddress, exec1Stage.machineAddress, exec2Stage.machineAddress, memoryStage.machineAddress, writeBackStage.machineAddress);
		cycle_count++;
		if (cycle_count > 300)
		{
			break;
		}
	}

	printf(" === Simulation Reports ===\n");
	printf("Non-Zero Registers....\n");
	for (int i = 0; i < sizeof(register_file) - 1; i++)
	{
		if (register_file[i])
			printf("  X%d, = %d\n", i, register_file[i]);
	}
	printf("Instruction Count Report...\n");
	printf("OPCODE - CNT\n");
	for (int i = 1; i < sizeof(instructionCounts); i++)
	{
		if (instructionCounts[i])
			printf("%s - %d\n", instructionCountsLabel[i], instructionCounts[i]);
	}
	printf("Total Instructions=%d Cycles=%d IPC= %.2f\n", total_instructions, cycle_count, (double)total_instructions / cycle_count);
	printf("\n");

	return 0;
}

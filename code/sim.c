#include "sim.h"

BufferRegisters_t pc;
BufferRegisters_t if_dr;
BufferRegisters_t dr_ex;
BufferRegisters_t ex1_ex2;
BufferRegisters_t ex2_mem;
BufferRegisters_t mem_wb;

#define CMA(buffer) ((buffer).currentData.MachineAddress)
#define NMA(buffer) ((buffer).nextData.MachineAddress)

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
const int COUNT_ID_MOV = 1;
const int COUNT_ID_EXIT = 2;
const int COUNT_ID_ADD = 3;
const int COUNT_ID_ADDI = 4;
const int COUNT_ID_SUB = 5;
const int COUNT_ID_SUBI = 6;
const int COUNT_ID_MUL = 7;
const int COUNT_ID_MULI = 8;
const int COUNT_ID_DIV = 9;
const int COUNT_ID_DIVI = 10;
const int COUNT_ID_LD = 11;
const int COUNT_ID_ST = 12;
const int COUNT_ID_B = 13;
const int COUNT_ID_CBZ = 14;
const int COUNT_ID_CBNZ = 15;
const int COUNT_ID_CBNEG = 16;

const int MEMORY_STEP = 4;
const int REGISTER_FILE_SIZE = 32;
const int INSTRUCTION_COUNT_SIZE = 17;
const int MAIN_MEMORY_SIZE = 0x2000;
int mainMemory[0x2000] = {};
int register_file[32] = {};
int cycle_count = 0;
int total_instructions = 0;
bool stall = false;
bool exit_program = false;
int instructionCounts[17] = {};
char *instructionCountsLabel[17] = {"NOP", "MOV", "EXIT", "ADD", "ADDI", "SUB", "SUBI", "MUL", "MULI", "DIV", "DIVI", "LD", "ST", "B", "CBZ", "CBNZ", "CBNEG"};
int hazerdReg;
char *hazerdBufferName = "";

void pulse()
{
	BufferRegisters_t *bufferRegs[] = {&pc, &if_dr, &dr_ex, &ex1_ex2, &ex2_mem, &mem_wb};

	for (int i = 0; i < 6; i++)
		bufferRegs[i]->currentData = bufferRegs[i]->nextData;
}

void fetch()
{
	int instruction = mainMemory[pc.currentData.value];
	if_dr.nextData.value = instruction;
	pc.nextData.value = pc.currentData.value + MEMORY_STEP;
	if_dr.nextData.MachineAddress = pc.currentData.value;
}

void decode()
{
	// Parce code into main segments
	int code = if_dr.currentData.value;
	int op = (code & 0xff000000) >> (4 * 6);
	int b1 = (code & 0x00ff0000) >> (4 * 4);
	int b2 = (code & 0x0000ff00) >> (4 * 2);
	int b3 = (code & 0x000000ff);
	int hazardRm = b3;
	int hazardRn = b2;

	// Hazerd detection data
	bool usingRm = false;
	bool usingRn = false;

	// R format
	if (op >= 0x02 && op <= 0x08 && ((op % 2) == 0))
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
	if (op >= 0x03 && op <= 0x09 && ((op % 2) == 1))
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
			dr_ex.nextData.CountId = COUNT_ID_ADDI;
			break;
		case 0x05:
			dr_ex.nextData.Op = ALU_OP_SUB;
			dr_ex.nextData.CountId = COUNT_ID_SUBI;
			break;
		case 0x07:
			dr_ex.nextData.Op = ALU_OP_MUL;
			dr_ex.nextData.CountId = COUNT_ID_MULI;
			break;
		case 0x09:
			dr_ex.nextData.Op = ALU_OP_DIV;
			dr_ex.nextData.CountId = COUNT_ID_DIVI;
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
		usingRm = true;
		usingRn = true;
		hazardRm = b1;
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
		if (op == 0x15 || op == 0x17 || op == 0x19)
		{
			usingRn = true;
			hazardRn = b1;
		}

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
	stall = checkDataHazerd(usingRm, hazardRm, usingRn, hazardRn);
	if (stall)
	{
		clearFlags(&dr_ex.nextData);
		pc.nextData = pc.currentData;
		if_dr.nextData = if_dr.currentData;
	}

	// Pass down memory step for debugging
	dr_ex.nextData.MachineAddress = if_dr.currentData.MachineAddress;
}

void exec1()
{
	ex1_ex2.nextData = dr_ex.currentData; // dr_ex --> ex1_ex2, ex1_ex2 values will be overwritten as needed

	if (dr_ex.currentData.Mov)
		ex1_ex2.nextData.value = dr_ex.currentData.operand2;

	if (dr_ex.currentData.Branch)
		ex1_ex2.nextData.BranchAddress = pc.currentData.value = pc.currentData.value + (MEMORY_STEP * dr_ex.currentData.operand2);

	if (dr_ex.currentData.Op == ALU_OP_ADD)
		ex1_ex2.nextData.value = dr_ex.currentData.operand1 + dr_ex.currentData.operand2;

	if (dr_ex.currentData.Op == ALU_OP_SUB)
		ex1_ex2.nextData.value = dr_ex.currentData.operand1 - dr_ex.currentData.operand2;
}

void exec2()
{
	ex2_mem.nextData = ex1_ex2.currentData; // ex1_ex2 --> ex2_mem, ex2_mem values will be overwritten as needed

	// Handle Branches
	if (ex1_ex2.currentData.Branch)
	{
		if ((ex1_ex2.currentData.BranchType == BRANCH_TYPE_B) ||
			(ex1_ex2.currentData.BranchType == BRANCH_TYPE_CBZ && ex1_ex2.currentData.Rt == 0) ||
			(ex1_ex2.currentData.BranchType == BRANCH_TYPE_CBNZ && ex1_ex2.currentData.Rt != 0) ||
			(ex1_ex2.currentData.BranchType == BRANCH_TYPE_CBNEG && ex1_ex2.currentData.Rt < 0))
		{
			// Branch Taken
			clearBuffers((BufferRegisters_t *[]){
							 &if_dr,
							 &dr_ex,
							 &ex1_ex2,
						 },
						 3);
			pc.nextData.value = dr_ex.currentData.BranchAddress;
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
	mem_wb.nextData = ex2_mem.currentData; // ex2_mem --> mem_wb, mem_wb values will be overwritten as needed

	if (ex2_mem.currentData.MemWrite)
		mainMemory[ex2_mem.currentData.value] = ex2_mem.currentData.Rt;
	if (ex2_mem.currentData.MemRead)
		mem_wb.nextData.value = mainMemory[ex2_mem.currentData.value];
}

void writeBack()
{
	instructionCounts[mem_wb.currentData.CountId] += 1; // count instructions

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

	if (fptr == NULL)
	{
		perror("Failed to open file\n");
		exit(1);
	}
	else
		printf("Opened file %s\n", argv[1]);

	while (!feof(fptr))
	{
		int address;
		int value;
		fscanf(fptr, "%x %x", &address, &value);
		mainMemory[address] = value;
	}
	fclose(fptr);
}

void clearFlags(Flags_t *src)
{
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
	BufferRegisters_t *nextRegs[] = {&dr_ex, &ex1_ex2, &ex2_mem, &mem_wb};
	char *regNames[] = {"ex1", "ex2", "mem", "wb"};

	const int FRSize = 4;

	for (int i = 0; i < FRSize; i++)
	{
		if (usingRm && nextRegs[i]->currentData.RegWrite && Rm == nextRegs[i]->currentData.Rd)
		{
			hazerdReg = Rm;
			hazerdBufferName = regNames[i];
			return true;
		}
	}

	for (int i = 0; i < FRSize; i++)
	{
		if (usingRn && nextRegs[i]->currentData.RegWrite && Rn == nextRegs[i]->currentData.Rd)
		{
			hazerdReg = Rn;
			hazerdBufferName = regNames[i];
			return true;
		}
	}

	// if (usingRm &&
	// 	((dr_ex.currentData.RegWrite && Rm == dr_ex.currentData.Rd) ||
	// 	 (ex1_ex2.currentData.RegWrite && Rm == ex1_ex2.currentData.Rd) ||
	// 	 (ex2_mem.currentData.RegWrite && Rm == ex2_mem.currentData.Rd) ||
	// 	 (mem_wb.currentData.RegWrite && Rm == mem_wb.currentData.Rd)))
	// 	return true;

	// if (usingRn &&
	// 	((dr_ex.currentData.RegWrite && Rn == dr_ex.currentData.Rd) ||
	// 	 (ex1_ex2.currentData.RegWrite && Rn == ex1_ex2.currentData.Rd) ||
	// 	 (ex2_mem.currentData.RegWrite && Rn == ex2_mem.currentData.Rd) ||
	// 	 (mem_wb.currentData.RegWrite && Rn == mem_wb.currentData.Rd)))
	// 	return true;

	return false;
}

void clearBuffers(BufferRegisters_t *buffers[], int count)
{
	for (int i = 0; i < count; i++)
	{
		clearFlags(&buffers[i]->currentData);
		clearFlags(&buffers[i]->nextData);
	}
}

void initialize()
{

	// set buffers to 0
	clearBuffers((BufferRegisters_t *[]){&pc, &if_dr, &dr_ex, &ex1_ex2, &ex2_mem, &mem_wb}, 6);

	// set registers to 0
	for (int i = 0; i < REGISTER_FILE_SIZE; i++)
		register_file[i] = 0;

	// set mainMemory to 0
	for (int i = 0; i < MAIN_MEMORY_SIZE; i++)
		mainMemory[i] = 0;

	// set instruction counts to 0
	for (int i = 0; i < INSTRUCTION_COUNT_SIZE; i++)
		instructionCounts[i] = 0;
}

void printReport()
{
	printf("=== Simulation Reports ===\n");

	printf("Non-Zero Registers....\n"); // print registers
	for (int i = 0; i < REGISTER_FILE_SIZE - 1; i++)
	{
		if (register_file[i])
			printf("  X%d = %d\n", i, register_file[i]);
	}

	printf("Instruction Count Report...\n"); // print instruction count
	printf("OPCODE - CNT\n");
	for (int i = 1; i < INSTRUCTION_COUNT_SIZE; i++)
	{
		if (instructionCounts[i])
			printf("%s - %d\n", instructionCountsLabel[i], instructionCounts[i]);
	}

	printf("\n");
	printf("Total Instructions=%d Cycles=%d IPC= %.2f\n", total_instructions, cycle_count, (double)total_instructions / cycle_count);
}

void printDebugInfo()
{

	int writeBackAd = mem_wb.currentData.MachineAddress;

	printf("== %5d | %8x | %8x | %8x | %8x | %8x | %8x |\n", cycle_count, CMA(if_dr), CMA(dr_ex), CMA(ex1_ex2), CMA(ex2_mem), CMA(mem_wb), writeBackAd);
	// printf("Next:    == %5x | %8x | %8x | %8x | %8x | %8x | %8x |\n", cycle_count, NMA(if_dr), NMA(dr_ex), NMA(ex1_ex2), NMA(ex2_mem), NMA(mem_wb), writeBackAd);

	if (hazerdBufferName != "")
	{
		printf("Data hazard... register X%d will be written by the instruction in the %s stage\n", hazerdReg, hazerdBufferName);
		hazerdBufferName = "";
		hazerdReg = 0;
	}
}

/*------------------------------------------------------------------------
	Main Function Definition
------------------------------------------------------------------------*/
int main(int argc, char **argv)
{
	// TODO: Code your simulator here
	// copy the input file to a vector
	initialize();
	if (argc < 1)
	{
		perror("No machine code file selected\n");
		return 1;
	}

	putMachineCodeIntoMemory(argv);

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

		printDebugInfo();
		cycle_count++;
		if (cycle_count >= 100)
		{
			printf("ERROR: Stopped suspected infinite loop\n");
			break;
		}
	}
	printReport();

	return 0;
}

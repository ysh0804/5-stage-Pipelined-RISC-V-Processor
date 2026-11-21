
// riscv_cpu.v - 5-stage pipelined RISC-V CPU Processor

module riscv_cpu (
    input         clk, reset,
    output [31:0] PC,
    input  [31:0] Instr,
    output        MemWrite,
    output [31:0] Mem_WrAddr, Mem_WrData,
    input  [31:0] ReadData,
    output [31:0] Result,
    output [ 2:0] funct3,
    output [31:0] PCW, ALUResultW, WriteDataW
);

wire        ALUSrc, RegWrite, MemWriteD, Branch, Jump, jalr;
wire [1:0]  ResultSrc, ASrc;
wire [2:0]  ImmSrc;
wire [3:0]  ALUControl;
wire [6:0]  opD;
wire [2:0]  funct3D;
wire        funct7b5D;

controller  c   (opD, funct3D, funct7b5D,
                ResultSrc, MemWriteD, ALUSrc,
                RegWrite, Branch, Jump, ImmSrc, ALUControl, ASrc, jalr);

datapath    dp  (clk, reset, ResultSrc,
                ALUSrc, RegWrite, MemWriteD, ImmSrc, ALUControl, ASrc, Branch, Jump, jalr,
                opD, funct3D, funct7b5D,
                PC, Instr, MemWrite, funct3, Mem_WrAddr, Mem_WrData, ReadData,
                Result, PCW, ALUResultW, WriteDataW);

endmodule

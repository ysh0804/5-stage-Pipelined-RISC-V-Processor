
// datapath.v - 5-stage pipelined datapath (F | D | E | M | W)

module datapath (
    input         clk, reset,
    // control signals, generated in Decode
    input [1:0]   ResultSrcD,
    input         ALUSrcD, RegWriteD, MemWriteD,
    input [2:0]   ImmSrcD,
    input [3:0]   ALUControlD,
    input [1:0]   ASrcD,
    input         BranchD, JumpD, JalrD,
    // to controller (Decode)
    output [6:0]  opD,
    output [2:0]  funct3D,
    output        funct7b5D,
    // instruction memory
    output [31:0] PC,
    input  [31:0] Instr,
    // data memory (Memory stage)
    output        MemWriteM,
    output [2:0]  Funct3M,
    output [31:0] Mem_WrAddr, Mem_WrData,
    input  [31:0] ReadData,
    // observation (Writeback stage)
    output [31:0] Result,
    output [31:0] PCW, ALUResultW, WriteDataW
);

// ---------------- wires ----------------
wire [31:0] PCJalr, PCNextF, PCPlus4F, PCTargetE;
wire [31:0] InstrD, PCD, PCPlus4D;
wire [31:0] RD1D, RD2D, ImmExtD;
wire [31:0] RD1E, RD2E, ImmExtE, PCE, PCPlus4E;
wire [31:0] FwdAE, WriteDataE, SrcAE, SrcBE, ALUResultE;
wire [31:0] ALUResultM, WriteDataM, PCPlus4M, PCM;
wire [31:0] ReadDataW, PCPlus4W;
wire [ 4:0] Rs1D, Rs2D, RdD, Rs1E, Rs2E, RdE, RdM, RdW;
wire [ 2:0] Funct3E;
wire [ 1:0] ResultSrcE, ResultSrcM, ResultSrcW, ASrcE;
wire [ 3:0] ALUControlE;
wire        RegWriteE, MemWriteE, JumpE, JalrE, BranchE, ALUSrcE;
wire        RegWriteM, RegWriteW;
wire        ALUZeroE, eqE, ltE, ltuE, TakeBranchE, PCSrcE, TakenE;
wire [ 1:0] ForwardAE, ForwardBE;
wire        StallF, StallD, FlushD, FlushE;

// ---------------- Fetch ----------------
mux2 #(32)     pcmux   (PCPlus4F, PCTargetE, PCSrcE, PCNextF);
mux2 #(32)     jalrmux (PCNextF, {ALUResultE[31:1], 1'b0}, JalrE, PCJalr);
reset_ff #(32) pcreg   (clk, reset, StallF, PCJalr, PC);
adder          pcadd4  (PC, 32'd4, PCPlus4F);

// ---------------- IF/ID ----------------
pl_reg_fd plfd (clk, StallD, FlushD | reset, Instr, PC, PCPlus4F,
                InstrD, PCD, PCPlus4D);

// ---------------- Decode ----------------
assign opD       = InstrD[6:0];
assign funct3D   = InstrD[14:12];
assign funct7b5D = InstrD[30];
assign Rs1D      = InstrD[19:15];
assign Rs2D      = InstrD[24:20];
assign RdD       = InstrD[11:7];

// regfile writes on the falling edge: WB write lands mid-cycle, ID read sees it
reg_file   rf  (clk, RegWriteW, Rs1D, Rs2D, RdW, Result, RD1D, RD2D);
imm_extend ext (InstrD[31:7], ImmSrcD, ImmExtD);

// ---------------- ID/EX ----------------
pl_reg_de plde (clk, reset, FlushE,
                RD1D, RD2D, ImmExtD, PCD, PCPlus4D,
                Rs1D, Rs2D, RdD, funct3D,
                RegWriteD, MemWriteD, JumpD, JalrD, BranchD, ALUSrcD,
                ResultSrcD, ASrcD, ALUControlD,
                RD1E, RD2E, ImmExtE, PCE, PCPlus4E,
                Rs1E, Rs2E, RdE, Funct3E,
                RegWriteE, MemWriteE, JumpE, JalrE, BranchE, ALUSrcE,
                ResultSrcE, ASrcE, ALUControlE);

// ---------------- Execute ----------------
// forwarded register operands (used by ALU, store data and branch compare)
mux3 #(32) fwdamux (RD1E, Result, ALUResultM, ForwardAE, FwdAE);
mux3 #(32) fwdbmux (RD2E, Result, ALUResultM, ForwardBE, WriteDataE);

assign eqE  = (FwdAE == WriteDataE);
assign ltE  = ($signed(FwdAE) < $signed(WriteDataE));
assign ltuE = (FwdAE < WriteDataE);

mux3 #(32) srcamux (FwdAE, PCE, 32'b0, ASrcE, SrcAE);      // after forwarding
mux2 #(32) srcbmux (WriteDataE, ImmExtE, ALUSrcE, SrcBE);  // store data is WriteDataE, not SrcBE
alu        alu_i   (SrcAE, SrcBE, ALUControlE, ALUResultE, ALUZeroE);
adder      pcaddbranch (PCE, ImmExtE, PCTargetE);
branching_unit bu  (Funct3E, eqE, ltE, ltuE, TakeBranchE);

assign PCSrcE = (BranchE & TakeBranchE) | JumpE;
assign TakenE = PCSrcE | JalrE;                             // anything that redirects the PC

// ---------------- EX/MEM ----------------
pl_reg_em plem (clk, reset,
                ALUResultE, WriteDataE, PCPlus4E, PCE,
                RdE, Funct3E, RegWriteE, MemWriteE, ResultSrcE,
                ALUResultM, WriteDataM, PCPlus4M, PCM,
                RdM, Funct3M, RegWriteM, MemWriteM, ResultSrcM);

// ---------------- Memory ----------------
assign Mem_WrAddr = ALUResultM;
assign Mem_WrData = WriteDataM;

// ---------------- MEM/WB ----------------
pl_reg_mw plmw (clk, reset,
                ALUResultM, ReadData, PCPlus4M, PCM, WriteDataM,
                RdM, RegWriteM, ResultSrcM,
                ALUResultW, ReadDataW, PCPlus4W, PCW, WriteDataW,
                RdW, RegWriteW, ResultSrcW);

// ---------------- Writeback ----------------
mux3 #(32) resultmux (ALUResultW, ReadDataW, PCPlus4W, ResultSrcW, Result);

// ---------------- Hazard unit ----------------
hazard_unit hu (Rs1D, Rs2D, Rs1E, Rs2E, RdE, RdM, RdW,
                RegWriteM, RegWriteW,
                ResultSrcE[0],              // 01 = load (jal/jalr are 10)
                TakenE,
                ForwardAE, ForwardBE, StallF, StallD, FlushD, FlushE);

endmodule

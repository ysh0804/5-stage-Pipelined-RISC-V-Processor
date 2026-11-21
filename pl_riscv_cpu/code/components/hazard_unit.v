
// hazard_unit.v - forwarding, load-use stall, branch/jump flush (combinational)

module hazard_unit (
    input  [4:0] Rs1D, Rs2D, Rs1E, Rs2E, RdE, RdM, RdW,
    input        RegWriteM, RegWriteW,
    input        ResultSrcE0,    // instruction in Execute is a load (ResultSrc = 01)
    input        PCSrcE,         // taken branch / jal / jalr, resolved in Execute
    output reg [1:0] ForwardAE, ForwardBE,   // 00 regfile, 01 ResultW, 10 ALUResultM
    output       StallF, StallD, FlushD, FlushE
);

always @(*) begin
    ForwardAE = 2'b00;
    ForwardBE = 2'b00;
    // M is younger than W, so M wins when both match
    if      (RegWriteM && (RdM != 5'd0) && (RdM == Rs1E)) ForwardAE = 2'b10;
    else if (RegWriteW && (RdW != 5'd0) && (RdW == Rs1E)) ForwardAE = 2'b01;
    if      (RegWriteM && (RdM != 5'd0) && (RdM == Rs2E)) ForwardBE = 2'b10;
    else if (RegWriteW && (RdW != 5'd0) && (RdW == Rs2E)) ForwardBE = 2'b01;
end

wire lwStall = ResultSrcE0 && ((RdE == Rs1D) || (RdE == Rs2D));

assign StallF = lwStall;
assign StallD = lwStall;
assign FlushE = lwStall | PCSrcE;
assign FlushD = PCSrcE;

endmodule

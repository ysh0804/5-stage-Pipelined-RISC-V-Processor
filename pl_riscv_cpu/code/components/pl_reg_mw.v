
// pipeline registers -> memory | writeback stage

module pl_reg_mw (
    input             clk, rst,
    input      [31:0] ALUResultM, ReadDataM, PCPlus4M, PCM, WriteDataM,
    input      [ 4:0] RdM,
    input             RegWriteM,
    input      [ 1:0] ResultSrcM,
    output reg [31:0] ALUResultW, ReadDataW, PCPlus4W, PCW, WriteDataW,
    output reg [ 4:0] RdW,
    output reg        RegWriteW,
    output reg [ 1:0] ResultSrcW
);

always @(posedge clk) begin
    if (rst) begin
        ALUResultW <= 0; ReadDataW <= 0; PCPlus4W <= 0; PCW <= 0;
        WriteDataW <= 0; RdW <= 0; RegWriteW <= 0; ResultSrcW <= 0;
    end else begin
        ALUResultW <= ALUResultM; ReadDataW <= ReadDataM; PCPlus4W <= PCPlus4M;
        PCW <= PCM; WriteDataW <= WriteDataM;
        RdW <= RdM; RegWriteW <= RegWriteM; ResultSrcW <= ResultSrcM;
    end
end

endmodule

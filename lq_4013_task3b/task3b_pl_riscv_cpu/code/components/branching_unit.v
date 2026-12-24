
// branching_unit.v - branch condition, evaluated in the Execute stage

module branching_unit (
    input [2:0] funct3,
    input       eq, lt, ltu,
    output reg  take
);

always @(*) begin
    case (funct3)
        3'b000:  take =  eq;   // beq
        3'b001:  take = ~eq;   // bne
        3'b100:  take =  lt;   // blt
        3'b101:  take = ~lt;   // bge
        3'b110:  take =  ltu;  // bltu
        3'b111:  take = ~ltu;  // bgeu
        default: take = 1'b0;
    endcase
end

endmodule

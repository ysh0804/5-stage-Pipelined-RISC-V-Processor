
// alu.v - arithmetic logic unit
// One shared adder/subtractor (add, sub, slt, sltu) and one shared barrel
// shifter (sll via bit-reversal, srl, sra) instead of one block per operation.

module alu #(parameter WIDTH = 32) (
    input       [WIDTH-1:0] a, b,
    input       [3:0] alu_ctrl,
    output reg  [WIDTH-1:0] alu_out,
    output      zero
);

// ---------------- shared adder / subtractor ----------------
// sub = 1 for sub, slt, sltu: a - b = a + ~b + 1
wire sub = (alu_ctrl == 4'b0001) | (alu_ctrl == 4'b0101) | (alu_ctrl == 4'b0110);
wire [WIDTH:0] sum = {1'b0, a} + {1'b0, b ^ {WIDTH{sub}}} + {{WIDTH{1'b0}}, sub};

wire lt  = (a[WIDTH-1] != b[WIDTH-1]) ? a[WIDTH-1] : sum[WIDTH-1];  // signed
wire ltu = ~sum[WIDTH];                                              // no carry-out = borrow

// ---------------- shared barrel shifter ----------------
// sll = reverse( srl( reverse(a) ) )
wire left = (alu_ctrl == 4'b0111);
wire sra  = (alu_ctrl == 4'b1001);

reg [WIDTH-1:0] a_rev;
integer k;
always @(*) for (k = 0; k < WIDTH; k = k + 1) a_rev[k] = a[WIDTH-1-k];

wire [WIDTH-1:0]  sh_in  = left ? a_rev : a;
wire              sh_fill = sra & a[WIDTH-1];
wire [WIDTH:0]    sh_ext = {sh_fill, sh_in};
wire [WIDTH:0]    sh_res = $signed(sh_ext) >>> b[4:0];

reg [WIDTH-1:0] sh_rev;
always @(*) for (k = 0; k < WIDTH; k = k + 1) sh_rev[k] = sh_res[WIDTH-1-k];

// ---------------- result select ----------------
always @(*) begin
    case (alu_ctrl)
        4'b0000: alu_out = sum[WIDTH-1:0];          // add
        4'b0001: alu_out = sum[WIDTH-1:0];          // sub
        4'b0010: alu_out = a & b;
        4'b0011: alu_out = a | b;
        4'b0100: alu_out = a ^ b;
        4'b0101: alu_out = {{(WIDTH-1){1'b0}}, lt};   // slt
        4'b0110: alu_out = {{(WIDTH-1){1'b0}}, ltu};  // sltu
        4'b0111: alu_out = sh_rev;                  // sll
        4'b1000: alu_out = sh_res[WIDTH-1:0];       // srl
        4'b1001: alu_out = sh_res[WIDTH-1:0];       // sra
        default: alu_out = 0;
    endcase
end

assign zero = (alu_out == 0);

endmodule

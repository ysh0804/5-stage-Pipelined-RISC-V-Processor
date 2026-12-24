
// data_mem.v - data memory (16 x 32-bit words = 64 bytes), byte/halfword/word access
// (smaller than the 64-word original: the memory is built from flip-flops, so
//  depth is the main driver of logic-element and register usage. The test
//  program touches byte addresses up to 40. To change the depth, edit MEM_SIZE
//  and AW together: MEM_SIZE = 2**AW.)
// funct3 selects the access size, as in the RISC-V load/store encodings:
//   stores: 000 sb, 001 sh, 010 sw
//   loads : 000 lb, 001 lh, 010 lw, 100 lbu, 101 lhu
// Read port is combinational (addressed word, extended per funct3).
// Write is synchronous and uses per-byte write enables, so a store never has
// to read the old word back (no read-modify-write, no second 64:1 read mux).

module data_mem #(parameter DATA_WIDTH = 32, ADDR_WIDTH = 32, AW = 7, MEM_SIZE = 128) (
    input       clk, wr_en,
    input [2:0] funct3,
    input       [ADDR_WIDTH-1:0] wr_addr, wr_data,
    output reg  [DATA_WIDTH-1:0] rd_data_mem
);

reg [DATA_WIDTH-1:0] data_ram [0:MEM_SIZE-1];

// word index = address bits [AW+1:2] (addresses wrap at MEM_SIZE words)
wire [AW-1:0] word_addr = wr_addr[AW+1:2];
wire [1:0] ba        = wr_addr[1:0];

// ---------------- write: replicate data into its lane, enable only those bytes ----------------
reg [3:0]            be;
reg [DATA_WIDTH-1:0] wd;
always @(*) begin
    case (funct3[1:0])
        2'b00:   begin wd = {4{wr_data[7:0]}};  be = 4'b0001 << ba;               end  // sb
        2'b01:   begin wd = {2{wr_data[15:0]}}; be = ba[1] ? 4'b1100 : 4'b0011;   end  // sh
        default: begin wd = wr_data;            be = 4'b1111;                     end  // sw
    endcase
end

always @(posedge clk) begin
    if (wr_en) begin
        if (be[0]) data_ram[word_addr][ 7: 0] <= wd[ 7: 0];
        if (be[1]) data_ram[word_addr][15: 8] <= wd[15: 8];
        if (be[2]) data_ram[word_addr][23:16] <= wd[23:16];
        if (be[3]) data_ram[word_addr][31:24] <= wd[31:24];
    end
end

// ---------------- read ----------------
wire [DATA_WIDTH-1:0] word = data_ram[word_addr];

reg [7:0]  b;
reg [15:0] h;
always @(*) begin
    case (ba)
        2'd0: b = word[ 7: 0];
        2'd1: b = word[15: 8];
        2'd2: b = word[23:16];
        default: b = word[31:24];
    endcase
    h = ba[1] ? word[31:16] : word[15:0];
    case (funct3)
        3'b000:  rd_data_mem = {{24{b[7]}},  b};   // lb
        3'b001:  rd_data_mem = {{16{h[15]}}, h};   // lh
        3'b010:  rd_data_mem = word;               // lw
        3'b100:  rd_data_mem = {24'b0, b};         // lbu
        3'b101:  rd_data_mem = {16'b0, h};         // lhu
        default: rd_data_mem = word;
    endcase
end

endmodule

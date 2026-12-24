module t2a_spi
#(
    parameter CPOL             = 1'b0,
    parameter CPHA             = 1'b0,
    parameter LSB_FIRST        = 1'b0,
    parameter SPI_WORD_LENGTH  = 8,
    parameter HALF_PERIOD      = 25
)
(
    input wire clk_50MHz,
    input wire rst_n,

    input wire start,
    input wire [SPI_WORD_LENGTH-1:0] tx_data,
    input wire miso_input,

    output reg sclk_out,
    output reg cs_out,
    output reg mosi_output,

    output reg [SPI_WORD_LENGTH-1:0] rx_data,
    output reg busy
);

//////////////////DO NOT MAKE ANY CHANGES ABOVE THIS LINE //////////////////

localparam integer CLK_COUNT_WIDTH =
    (HALF_PERIOD < 2) ? 1 : $clog2(HALF_PERIOD + 1);

localparam integer EDGE_COUNT_WIDTH =
    (SPI_WORD_LENGTH < 1) ? 1 : $clog2(2 * SPI_WORD_LENGTH + 1);

reg [SPI_WORD_LENGTH-1:0] tx_shift_reg;
reg [SPI_WORD_LENGTH-1:0] rx_shift_reg;

reg [CLK_COUNT_WIDTH-1:0] clk_count;
reg [EDGE_COUNT_WIDTH-1:0] edge_count;

always @(posedge clk_50MHz or negedge rst_n) begin
    if (!rst_n) begin
        tx_shift_reg <= {SPI_WORD_LENGTH{1'b0}};
        rx_shift_reg <= {SPI_WORD_LENGTH{1'b0}};

        clk_count    <= 0;
        edge_count   <= 0;

        sclk_out     <= 1'b0;
        cs_out       <= 1'b1;
        mosi_output  <= 1'b0;

        rx_data      <= {SPI_WORD_LENGTH{1'b0}};
        busy         <= 1'b0;
    end
    else begin

        // IDLE: wait for a start request
        if (!busy) begin
            sclk_out    <= 1'b0;
            cs_out      <= 1'b1;
            busy        <= 1'b0;
            mosi_output <= 1'b0;

            clk_count   <= 0;
            edge_count  <= 0;

            if (start) begin
                // Capture transmit data at transfer start
                tx_shift_reg <= tx_data << 1;
                rx_shift_reg <= {SPI_WORD_LENGTH{1'b0}};

                // Present the first bit before the first SCLK rising edge
                mosi_output <= tx_data[SPI_WORD_LENGTH-1];

                // Begin the transfer
                sclk_out   <= 1'b0;
                cs_out     <= 1'b0;
                busy       <= 1'b1;

                clk_count  <= 0;
                edge_count <= 0;
            end
        end

        // TRANSFER: generate SCLK and exchange bits
        else begin

            if (clk_count == HALF_PERIOD) begin

                // Registered SCLK toggle
                sclk_out <= ~sclk_out;

                // First edge occurs HALF_PERIOD + 1 cycles after start.
                // Subsequent edges occur HALF_PERIOD cycles apart.
                clk_count <= 1;

                edge_count <= edge_count + 1'b1;

                // Rising SCLK edge: sample MISO
                if (sclk_out == 1'b0) begin

                    rx_shift_reg <=
                        (rx_shift_reg << 1) | miso_input;

                end

                // Falling SCLK edge: prepare the next MOSI bit
                else begin

                    // Last falling edge completes the transfer
                    if (edge_count == (2 * SPI_WORD_LENGTH - 1)) begin

                        sclk_out <= 1'b0;
                        cs_out   <= 1'b1;
                        busy     <= 1'b0;

                        // Publish received data only after completion
                        rx_data <= rx_shift_reg;

                        clk_count  <= 0;
                        edge_count <= 0;

                    end
                    else begin

                        // Shift the next transmit bit into position
                        tx_shift_reg <= tx_shift_reg << 1;
                        mosi_output  <= tx_shift_reg[SPI_WORD_LENGTH-1];

                    end
                end
            end

            else begin
                clk_count <= clk_count + 1'b1;
            end
        end
    end
end

//////////////////DO NOT MAKE ANY CHANGES BELOW THIS LINE //////////////////

endmodule
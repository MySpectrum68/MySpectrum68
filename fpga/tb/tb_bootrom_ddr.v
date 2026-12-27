`timescale 1ns/1ps

// Streams rom/boot.rom through the byte-wide MiSTer ioctl interface and
// checks that bootrom_ddr writes every 16-bit word to the right DDR address.
//
// Run from console/tb:
//   iverilog -g2012 -o /tmp/tb_bootrom_ddr tb_bootrom_ddr.v ../rtl/bootrom_ddr.v
//   vvp /tmp/tb_bootrom_ddr
module tb_bootrom_ddr;
    reg clk = 0;
    always #10 clk = ~clk;              // 50 MHz

    reg         reset = 1;
    reg         ioctl_download = 0;
    reg [15:0]  ioctl_index = 0;
    reg         ioctl_wr = 0;
    reg [26:0]  ioctl_addr = 0;
    reg [7:0]   ioctl_dout = 0;
    reg         mem_ready = 0;

    wire        ioctl_wait;
    wire        rom_loaded;
    wire        rom_from_sd;
    wire        mem_req;
    wire [22:0] mem_addr;
    wire [15:0] mem_din;

    bootrom_ddr dut (
        .clk(clk), .reset(reset),
        .ioctl_download(ioctl_download), .ioctl_index(ioctl_index),
        .ioctl_wr(ioctl_wr), .ioctl_addr(ioctl_addr), .ioctl_dout(ioctl_dout),
        .mem_ready(mem_ready), .ioctl_wait(ioctl_wait),
        .rom_loaded(rom_loaded), .rom_from_sd(rom_from_sd),
        .mem_req(mem_req), .mem_addr(mem_addr), .mem_din(mem_din)
    );

    reg [7:0] rom [0:131071];
    reg [7:0] got [0:131071];
    integer fd, n, a;
    integer errors = 0;

    // Delayed DDR write model.  mem_ready is a one-cycle pulse and no new
    // request is accepted until the previous one has completed.
    reg       active = 0;
    reg [2:0] delay = 0;
    always @(posedge clk) begin
        mem_ready <= 1'b0;
        if (reset) begin
            active <= 1'b0;
            delay  <= 3'd0;
        end else if (mem_req && !active && !mem_ready) begin
            active <= 1'b1;
            delay  <= 3'd3;
        end else if (active) begin
            if (delay == 0) begin
                got[mem_addr]     <= mem_din[15:8];
                got[mem_addr + 1] <= mem_din[7:0];
                mem_ready         <= 1'b1;
                active            <= 1'b0;
            end else begin
                delay <= delay - 1'b1;
            end
        end
    end

    initial begin
        for (a = 0; a < 131072; a = a + 1) got[a] = 8'h00;

        fd = $fopen("../../rom/boot.rom", "rb");
        if (fd == 0) begin
            $display("FAIL: cannot open ../../rom/boot.rom");
            $finish;
        end
        n = $fread(rom, fd);
        $fclose(fd);
        if (n != 131072) begin
            $display("FAIL: expected 131072 ROM bytes, got %0d", n);
            $finish;
        end

        repeat (8) @(posedge clk);
        reset = 0;

        // Automatic boot.rom upload uses index 0.  The test host pauses while
        // ioctl_wait is asserted, just like hps_io/Main do.
        @(negedge clk);
        ioctl_download = 1'b1;
        for (a = 0; a < n; a = a + 1) begin
            while (ioctl_wait) @(negedge clk);
            @(negedge clk);
            ioctl_wr   = 1'b1;
            ioctl_addr = a[26:0];
            ioctl_dout = rom[a];
            @(negedge clk);
            ioctl_wr   = 1'b0;
        end
        ioctl_download = 1'b0;

        wait (rom_loaded == 1'b1);
        repeat (4) @(posedge clk);

        for (a = 0; a < 131072; a = a + 1) begin
            if (got[a] !== rom[a]) begin
                if (errors < 8)
                    $display("FAIL: byte %0d got %02x expected %02x", a, got[a], rom[a]);
                errors = errors + 1;
            end
        end

        $display("bootrom_ddr: %0d/131072 bytes wrong, rom_loaded=%b, rom_from_sd=%b",
                 errors, rom_loaded, rom_from_sd);

        // Manual F1 uses index 1.  Re-reset the loader and verify that a short
        // index-1 upload is accepted as well.
        @(negedge clk);
        reset = 1'b1;
        repeat (4) @(posedge clk);
        reset = 1'b0;
        @(negedge clk);
        ioctl_download = 1'b1;
        ioctl_index    = 16'd1;
        for (a = 0; a < 4; a = a + 1) begin
            while (ioctl_wait) @(negedge clk);
            @(negedge clk);
            ioctl_wr   = 1'b1;
            ioctl_addr = a[26:0];
            ioctl_dout = (a == 0) ? 8'hDE : (a == 1) ? 8'hAD :
                         (a == 2) ? 8'hBE : 8'hEF;
            @(negedge clk);
            ioctl_wr   = 1'b0;
        end
        ioctl_download = 1'b0;
        wait (rom_loaded == 1'b1);
        repeat (4) @(posedge clk);

        if (got[0] !== 8'hDE || got[1] !== 8'hAD ||
            got[2] !== 8'hBE || got[3] !== 8'hEF) begin
            $display("FAIL: index-1 upload did not reach DDR");
            errors = errors + 1;
        end

        if (errors == 0)
            $display("RESULT: PASS");
        else
            $display("RESULT: FAIL");
        $finish;
    end
endmodule

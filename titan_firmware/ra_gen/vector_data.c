/* generated vector source file - do not edit */
        #include "bsp_api.h"
        /* Do not build these data structures if no interrupts are currently allocated because IAR will have build errors. */
        #if VECTOR_DATA_IRQ_COUNT > 0
        BSP_DONT_REMOVE const fsp_vector_t g_vector_table[BSP_ICU_VECTOR_NUM_ENTRIES] BSP_PLACE_IN_SECTION(BSP_SECTION_APPLICATION_VECTORS) =
        {
                        [0] = ceu_isr, /* CEU CEUI (CEU interrupt) */
            [1] = sci_b_uart_rxi_isr, /* SCI8 RXI (Receive data full) */
            [2] = sci_b_uart_txi_isr, /* SCI8 TXI (Transmit data empty) */
            [3] = sci_b_uart_tei_isr, /* SCI8 TEI (Transmit end) */
            [4] = sci_b_uart_eri_isr, /* SCI8 ERI (Receive error) */
            [5] = glcdc_line_detect_isr, /* GLCDC LINE DETECT (Specified line) */
            [6] = mipi_dsi_seq0_isr, /* MIPIDSI SEQ0 (Sequence operation channel 0 interrupt) */
            [7] = mipi_dsi_seq1_isr, /* MIPIDSI SEQ1 (Sequence operation channel 1 interrupt) */
            [8] = mipi_dsi_vin1_isr, /* MIPIDSI VIN1 (Video-Input operation channel1 interrupt) */
            [9] = mipi_dsi_rcv_isr, /* MIPIDSI RCV (DSI packet receive interrupt) */
            [10] = mipi_dsi_ferr_isr, /* MIPIDSI FERR (DSI fatal error interrupt) */
            [11] = mipi_dsi_ppi_isr, /* MIPIDSI PPI (DSI D-PHY PPI interrupt) */
            [12] = drw_int_isr, /* DRW INT (DRW interrupt) */
            [13] = rm_ethosu_isr, /* NPU IRQ (NPU IRQ) */
            [14] = sci_b_uart_rxi_isr, /* SCI0 RXI (Receive data full) */
            [15] = sci_b_uart_txi_isr, /* SCI0 TXI (Transmit data empty) */
            [16] = sci_b_uart_tei_isr, /* SCI0 TEI (Transmit end) */
            [17] = sci_b_uart_eri_isr, /* SCI0 ERI (Receive error) */
            [18] = sci_b_uart_rxi_isr, /* SCI5 RXI (Receive data full) */
            [19] = sci_b_uart_txi_isr, /* SCI5 TXI (Transmit data empty) */
            [20] = sci_b_uart_tei_isr, /* SCI5 TEI (Transmit end) */
            [21] = sci_b_uart_eri_isr, /* SCI5 ERI (Receive error) */
            [22] = sci_b_uart_rxi_isr, /* SCI6 RXI (Receive data full) */
            [23] = sci_b_uart_txi_isr, /* SCI6 TXI (Transmit data empty) */
            [24] = sci_b_uart_tei_isr, /* SCI6 TEI (Transmit end) */
            [25] = sci_b_uart_eri_isr, /* SCI6 ERI (Receive error) */
            [26] = sdhimmc_accs_isr, /* SDHIMMC1 ACCS (Card access) */
            [27] = sdhimmc_card_isr, /* SDHIMMC1 CARD (Card detect) */
            [28] = dmac_int_isr, /* DMAC1 INT (DMAC1 transfer end) */
        };
        #if BSP_FEATURE_ICU_HAS_IELSR
        const bsp_interrupt_event_t g_interrupt_event_link_select[BSP_ICU_VECTOR_NUM_ENTRIES] =
        {
            [0] = BSP_PRV_VECT_ENUM(EVENT_CEU_CEUI,GROUP0), /* CEU CEUI (CEU interrupt) */
            [1] = BSP_PRV_VECT_ENUM(EVENT_SCI8_RXI,GROUP1), /* SCI8 RXI (Receive data full) */
            [2] = BSP_PRV_VECT_ENUM(EVENT_SCI8_TXI,GROUP2), /* SCI8 TXI (Transmit data empty) */
            [3] = BSP_PRV_VECT_ENUM(EVENT_SCI8_TEI,GROUP3), /* SCI8 TEI (Transmit end) */
            [4] = BSP_PRV_VECT_ENUM(EVENT_SCI8_ERI,GROUP4), /* SCI8 ERI (Receive error) */
            [5] = BSP_PRV_VECT_ENUM(EVENT_GLCDC_LINE_DETECT,GROUP5), /* GLCDC LINE DETECT (Specified line) */
            [6] = BSP_PRV_VECT_ENUM(EVENT_MIPIDSI_SEQ0,GROUP6), /* MIPIDSI SEQ0 (Sequence operation channel 0 interrupt) */
            [7] = BSP_PRV_VECT_ENUM(EVENT_MIPIDSI_SEQ1,GROUP7), /* MIPIDSI SEQ1 (Sequence operation channel 1 interrupt) */
            [8] = BSP_PRV_VECT_ENUM(EVENT_MIPIDSI_VIN1,GROUP0), /* MIPIDSI VIN1 (Video-Input operation channel1 interrupt) */
            [9] = BSP_PRV_VECT_ENUM(EVENT_MIPIDSI_RCV,GROUP1), /* MIPIDSI RCV (DSI packet receive interrupt) */
            [10] = BSP_PRV_VECT_ENUM(EVENT_MIPIDSI_FERR,GROUP2), /* MIPIDSI FERR (DSI fatal error interrupt) */
            [11] = BSP_PRV_VECT_ENUM(EVENT_MIPIDSI_PPI,GROUP3), /* MIPIDSI PPI (DSI D-PHY PPI interrupt) */
            [12] = BSP_PRV_VECT_ENUM(EVENT_DRW_INT,GROUP4), /* DRW INT (DRW interrupt) */
            [13] = BSP_PRV_VECT_ENUM(EVENT_NPU_IRQ,GROUP5), /* NPU IRQ (NPU IRQ) */
            [14] = BSP_PRV_VECT_ENUM(EVENT_SCI0_RXI,GROUP6), /* SCI0 RXI (Receive data full) */
            [15] = BSP_PRV_VECT_ENUM(EVENT_SCI0_TXI,GROUP7), /* SCI0 TXI (Transmit data empty) */
            [16] = BSP_PRV_VECT_ENUM(EVENT_SCI0_TEI,GROUP0), /* SCI0 TEI (Transmit end) */
            [17] = BSP_PRV_VECT_ENUM(EVENT_SCI0_ERI,GROUP1), /* SCI0 ERI (Receive error) */
            [18] = BSP_PRV_VECT_ENUM(EVENT_SCI5_RXI,GROUP2), /* SCI5 RXI (Receive data full) */
            [19] = BSP_PRV_VECT_ENUM(EVENT_SCI5_TXI,GROUP3), /* SCI5 TXI (Transmit data empty) */
            [20] = BSP_PRV_VECT_ENUM(EVENT_SCI5_TEI,GROUP4), /* SCI5 TEI (Transmit end) */
            [21] = BSP_PRV_VECT_ENUM(EVENT_SCI5_ERI,GROUP5), /* SCI5 ERI (Receive error) */
            [22] = BSP_PRV_VECT_ENUM(EVENT_SCI6_RXI,GROUP6), /* SCI6 RXI (Receive data full) */
            [23] = BSP_PRV_VECT_ENUM(EVENT_SCI6_TXI,GROUP7), /* SCI6 TXI (Transmit data empty) */
            [24] = BSP_PRV_VECT_ENUM(EVENT_SCI6_TEI,GROUP0), /* SCI6 TEI (Transmit end) */
            [25] = BSP_PRV_VECT_ENUM(EVENT_SCI6_ERI,GROUP1), /* SCI6 ERI (Receive error) */
            [26] = BSP_PRV_VECT_ENUM(EVENT_SDHIMMC1_ACCS,GROUP2), /* SDHIMMC1 ACCS (Card access) */
            [27] = BSP_PRV_VECT_ENUM(EVENT_SDHIMMC1_CARD,GROUP3), /* SDHIMMC1 CARD (Card detect) */
            [28] = BSP_PRV_VECT_ENUM(EVENT_DMAC1_INT,GROUP4), /* DMAC1 INT (DMAC1 transfer end) */
        };
        #endif
        #endif
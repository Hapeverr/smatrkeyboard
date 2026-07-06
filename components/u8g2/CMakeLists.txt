# u8g2 图形库（上游 oled-ui-astra 自带副本，纯 C，自包含）
# 混合方案里仅用它的「绘图 + 字体 + 内存 buffer」，不用它直接驱动硬件。
# 41 个 .c 用 GLOB 自动收集，避免手列。
file(GLOB U8G2_SRCS "*.c")

idf_component_register(
    SRCS ${U8G2_SRCS}
    INCLUDE_DIRS "."
)

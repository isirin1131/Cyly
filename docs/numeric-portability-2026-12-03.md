# 数值系统 · alpha 基线定稿记录

定稿日期：2026-12-06。数值规则已收拢到 [语言规范 0.6](language-spec.typ)。本文记录本轮取舍与实现入口；此前逐项提案结束评审，不再作为进入前端实现的前置任务。

## 本版采用

沿用定宽整数、`f32/f64`、同类型运算与比较、显式 `.to()`、字面量上下文定型和运行期整数回绕。跨数值类型比较继续要求显式转换；alpha 不扩展混合数值比较。浮点 `%`、`%=` 保留现有 LLVM `frem` 语义及常量求值能力，本版不采用此前删除提案。

整数除余直接采用 LLVM `sdiv/srem/udiv/urem` 的操作前提，取消最小负数除以 `-1` 必须 Trap 的额外保证。非法移位和浮点转整数保留现有 `poison` 边界，不统一扩大为执行级 UB，也不加入掩码、饱和或失败协议。

浮点以 LLVM 运算和目标环境为基础，不默认开启 fast-math。次正规数处理由目标实现记录，IR 假设须与执行环境一致；不为平台一致性补软件模拟。算术 NaN 不统一编码，不承诺跨目标、优化级别及常量折叠逐位相同；普通表示传递沿用 LLVM 规则。

字面量直接按目标格式舍入；浮点定型舍入后为有限值就接受，包括零和次正规数，舍入为无穷则报错。显式转换、浮点运算仍可产生无穷与 NaN。在要求常量的位置，实际求值遇到数值 `poison` 或 UB 报错；保留短路和既有常量零除数、整数常量溢出诊断，不把额外的全面静态证明变成前端要求。

## 目标与阶段

只承诺可以兑现的行为，绝不为跨平台一致性损害平台的机器优势。实现记录 LLVM 版本、CPU 扩展、ABI、浮点环境和辅助库，按接入进度验证普通代码及已承诺行为。正文明确规定的规则继续约束代码生成，允许的目标差异不授权随意改变其他规则。

此前调研的 `x86_64`、小端 `aarch64`、小端 `armv7` 及 Cortex-M／Thumb、`riscv32/riscv64`、`wasm32`、`loongarch64`、`powerpc64le` 保留为目标候选，不构成 alpha 全量支持承诺。

下一步直接实现 [首个前端里程碑](README.md#实现范围与约定)：词法、语法、AST 输出及错误定位。完整类型检查和 LLVM 接入随后推进；更完整的覆盖及前端自举等里程碑放在 beta。beta 同样遵守机器优势优先的原则。

## 提交历史中的取舍依据

[819ff7a](https://github.com/isirin1131/Cyly/commit/819ff7a9bc96ad6524dfc269ae093b5bd696b18a) 确立自洽、实用和按需简化的起点；[db3c776](https://github.com/isirin1131/Cyly/commit/db3c776dd4f845929516c20dcf96f3a70bc84c0a) 引入显式转换及 LLVM 数值边界；[11c13ed](https://github.com/isirin1131/Cyly/commit/11c13eda88f7c9ef56b62def2a74fbd08309166a) 补齐浮点取余。[06d8935](https://github.com/isirin1131/Cyly/commit/06d89359ed90809754dcb483cfa6ca91ffaf0410) 的全面一致性及裁剪方案属于探索，后续取舍以本版规范为准。设计方向见 [哲学记录](design-philosophy.md)。

## 实现参考

核对依据为 LLVM 官方的 [整数除法](https://llvm.org/docs/LangRef.html#sdiv-instruction)、[整数取余](https://llvm.org/docs/LangRef.html#srem-instruction)、[移位](https://llvm.org/docs/LangRef.html#shl-instruction)、[浮点转换](https://llvm.org/docs/LangRef.html#fptosi-to-instruction)、[浮点环境](https://llvm.org/docs/LangRef.html#floating-point-environment)、[NaN 行为](https://llvm.org/docs/LangRef.html#behavior-of-floating-point-nan-values)及 [UB 手册](https://llvm.org/docs/UndefinedBehavior.html)。接入时固定 LLVM 版本，不能让上游文档更新自动改写语言承诺。

此前的掩码汇编实验和精确有理数舍入核对可作实现参考，未构成全部目标的运行验证。规范示例尚未经过完整 Cyly 编译器执行验证。

# Lab5 COW 测试 · 林子媛 2410936

在有 Python 3.8+、Make、RV64 交叉编译器和 `qemu-system-riscv64` 的 Linux 容器中，从 Lab5 根目录运行：

```bash
python3 tests/cow/run.py
```

默认依次运行 `vm`、`user`、`exit`；也可单独指定用例，例如 `python3 tests/cow/run.py user`。非默认工具用 `--gcc-prefix`、`--qemu` 指定，已有源码快照用 `--source /path/to/code` 指定。脚本为每个用例创建全新构建目录，控制台会显示本地日志根目录；不会使用 `/lab`、占用 GDB 端口或把 `bin/`、`obj/` 和日志写入仓库。

| 用例 | 验收内容 |
| --- | --- |
| `vm`（`cow_vm.inc`） | 在一次性镜像中用真实 PMM/VMM 测试：`CLONE_VM` 不改页表；fork 准备到一半缺内存不改父 PTE，实际 `do_fork` 失败不登记子进程；三个地址空间共享同一帧、只读页无 COW 标志、保留空洞；写时 OOM 后可重试并只消耗一个数据页；跨页 `copy_to_user` 隔离，第二页 OOM 时不写部分数据；最后一份引用可原地恢复写权限；释放后 PMM 计数恢复。 |
| `user`（`cowtest.c`） | 在正常用户态用实际 store、`fork()` 和 `waitpid()` 测试父子分别写数据/栈、嵌套 fork、原本只读页不能写、内核退出码能写入合法的 COW 目标。没有替换系统调用或生命周期实现。 |
| `exit` | 原版整合内核，不添加测试钩子，运行默认用户程序并检查内核收尾。 |
| `forktest`、`forktree` | 可选压力回归，核对 32 个子编号或 31 个树路径，并要求内核收尾也通过。用 `python3 tests/cow/run.py forktest forktree` 运行。早期专项运行中两项均到达收尾断言。修复后，马禹翔复测两项均通过内存自检。 [COW 专项记录](../../report/report.md#cow-design) · [整合复测](../../report/report.md#final-validation) |

`vm` 只在临时复制的 `proc.c` 引入测试文件，并在临时 `kern_init` 调用测试，使测试能复用实际的地址空间创建/销毁函数；`user` 只复制独立用户程序并用原 `build-cowtest` 目标。脚本同时检查预期输出、内核收尾和 panic/超时；没有把 QEMU 退出码 0 当作通过。完整日志仅本地保留。

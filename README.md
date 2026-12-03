# sukd — 无需 Magisk 的持久 root 通道（展锐 UD710 / Android 9）

> ## ⚠️ 实践范围警告
>
> **本仓库的全部内容只在唯一一台设备上验证过：科大讯飞学习机 `TX20-Q20`**
> （`ud710` chip2、Android 9、`iFLY_V1.03.7`、`ro.boot.flash.locked=0`、SELinux `Permissive`）。
>
> **其他任何机型都没有实践过**，包括但不限于：同为 UD710 的 C10/A10/其他学习机、其他展锐芯片（T610/T760/SC9863A 等）、其他 Android 版本。以下前提在别的机器上**可能完全不成立**：
>
> - `/system/etc/init/cmd_services.rc` 是否存在、是否 `user root`、是否由 `persist.sys.cmdservice.enable` 触发、socket 名是否 `cmd_skt`
> - SELinux 是否 `Permissive`（`Enforcing` 下 `setprop` 与抽象 socket 连接都会被拦）
> - `/data` 是否 `nosuid`
> - 抽象 socket 是否没有 DAC 限制
>
> 刷分区、改 system 属性、装常驻 root 服务都可能让设备无法开机；出事只能用 `spd_dump` 从 BROM 回滚。**动手前务必备份原厂 `boot` / `vbmeta`，并确认你有能恢复的手段。** 仓库作者不对任何一台没实践过的机器负责。

面向 `boot` 分区 **没有 ramdisk** 的展锐设备：这类机器刷 Magisk 补丁 `boot` 后，内核会改走 Magisk 塞进去的 10MB ramdisk，first-stage `init` 起不来，LK 看门狗超时 → 复位一次 → 回落 `recovery`（开机看到 BL 解锁警告后画面重来一遍，就是这个过程）。

本工具绕开 Magisk，用系统自带的 root 服务把 root 能力常驻化。

## 原理

```
        ┌──────────────┐  setprop                ┌────────────────────┐
  adb ──┤ 任意 shell   ├────────────────────────►│ init: cmd_services │
        └──────────────┘ persist.sys.cmdservice │ user root, oneshot │
                                                 └─────────┬──────────┘
                                                           │ popen()
                                            ┌──────────────▼───────────────┐
                                            │  /data/local/tmp/sukd        │
                                            │  root 守护，抽象 socket @sukd│
                                            └──────────────▲───────────────┘
                                                           │ SO_PEERCRED 校验 uid
                                            ┌──────────────┴───────────────┐
                                            │  /data/local/tmp/su (客户端) │
                                            │  由目标 App 直接 exec        │
                                            └──────────────────────────────┘
```

关键点：`/data` 挂载带 `nosuid`，setuid 的 `su` 完全无效；所以授权不靠文件权限，靠 **socket 对端 uid（`SO_PEERCRED`）**，白名单在 `/data/local/tmp/sukd.allow`。

## 组成

| 文件 | 作用 |
|---|---|
| `src/cmdc.c` | 连展锐 `@cmd_skt` 抽象 socket，以 root 执行一条命令（提权入口） |
| `src/sukd.c` | root 守护进程，抽象 socket `@sukd`，按 `SO_PEERCRED` 校验调用者 uid |
| `src/suc.c` | 客户端，编译成 `su`，任意 uid 可执行，`su -c "cmd"` 用法 |
| `scripts/rootctl.sh` | 在设备上启停守护、管理白名单 |

## 编译

```sh
make            # 或者直接：
gcc -O2 -static -o sukd src/sukd.c
gcc -O2 -static -o su   src/suc.c
gcc -O2 -static -o cmdc src/cmdc.c
```

只用 musl/glibc 静态链接，aarch64 产物可直接跑在 Android 9 上。

## 部署

```sh
adb push sukd su cmdc /data/local/tmp/
adb shell chmod 755 /data/local/tmp/sukd /data/local/tmp/su /data/local/tmp/cmdc
adb push scripts/rootctl.sh /data/local/tmp/
adb shell sh /data/local/tmp/rootctl.sh start
```

第一次启动前先把要用 root 的 App uid 写进白名单（`su` 第一次调用被拒时，日志里会打印对方 uid）：

```sh
adb shell su -c "echo 10123 >> /data/local/tmp/sukd.allow"
```

App 侧只需要：

```java
Runtime.getRuntime().exec(new String[]{"/data/local/tmp/su", "-c", "id"});
```

## 限制

- 依赖 `cmd_services` 存在（展锐 SPRD 平台自带，`/system/etc/init/cmd_services.rc`）。
- 重启后守护不会自动起来，需要重新 `rootctl.sh start`；想开机自启要给 `cmd_services` 找一个开机触发点，或改成 init service。
- 没有 su 管理 UI，白名单是纯文本，等于“写进白名单即有全权 root”。
- 只适用于解锁 BL、SELinux Permissive 的调试机。

## 参考资料

- 展锐 `cmd_services`：`user root`、`class main`、`disabled`，`on property:persist.sys.cmdservice.enable=enable` 启动，内部 `socket_local_server("cmd_skt")` + `popen(cmd + " 2>&1")`。
- 为什么 Magisk 在这类机器上必进 rec：`boot` 头部 `ramdisk_size = 0`，Magisk 补丁后 `ramdisk_size = 10158021`（gzip），内核改走 ramdisk 而 first-stage 缺失，LK 复位回落。
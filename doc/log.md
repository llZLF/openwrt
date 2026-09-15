# PWL/WAPI 三次握手开发日志

## 2026-07-18 阶段六静态成对单播实机证据与 r5 探针修复

- STA 最新日志 `pwl-stage6-boot-STA-20260704-175456.tar.gz` 已正式 PASS：MSG1/2/3、
  pairwise key 安装、RK TX/RX backend、submit/complete 全部成立；静态地址
  `192.168.50.2 -> 192.168.50.1` ping 8/8，RK `complete/irq` 各增加 30，
  `error/timeout` 零增长。
- AP 最新日志 `pwl-stage6-boot-AP-20260628-132612.tar.gz` 中，握手、装钥、RK TX/RX
  和明文交付同样成立，首轮 RK `complete/irq` 各增加 32 且无硬件错误。旧探针记录了
  AP 主动 ping 为 0/8；同时旧规则还错误地把
  `group=1 reason=no_matching_pwl_key` 的预期组播 fail-closed 当成成对单播失败。
  AP 主动 ICMP 回包的主机层原因由 r5 归档中的 IPv4/firewall 诊断继续定位。
- r5 改为 STA 主动产生 ping 流量、AP 被动观察 15 秒；一轮 STA ping 往返同时覆盖
  STA TX/AP RX 和 AP TX/STA RX。AP 不再另起并发 ping，但仍必须看到双向 RK 完成、
  RK 计数正增长以及 `error/timeout` 零增长。
- 无组密钥时的组播/广播仍然 fail-closed，并在报告中单独标记为当前限制；只有非预期
  plaintext drop、Stage5 TX drop 或 Stage6 RX drop 才会导致成对单播探针失败。
- r5 联调包：`doc/pwl_stage6_all_in_one_20260718_r5.tar.gz`，SHA256：
  `a459614fa90ebd46d3b3d3241d82f992c9355e8fc13d8ed72ba60971fb0ac971`。包内全部
  IPK 和脚本哈希、POSIX shell 语法及 AP/STA 真实日志规则回放均已通过；还需在双板
  上用 r5 再跑一次，使 AP 的最终 `probe_rc=0` 验收记录落盘。

## 2026-07-18 阶段六从启动到静态单播的一键联调脚本

- 新增 `doc/pwl_stage6_boot_static_test.sh`，同一脚本按 `AP`/`STA` 角色运行；从停止
  旧进程、加载 RK/mac80211 模块、阶段六 preflight、启动认证进程开始，自动等待
  三次握手和 TX/RX RK backend ready，再配置静态地址、固定邻居并运行阶段六探针。
- AP 默认读取 `/root/hostapd_2g.conf`，STA 默认读取 `/root/wpa.conf`；配置正文不复制
  到日志包，避免主动归档配置中的敏感材料。
- 探针默认最多重试三次；r5 由 STA 主动 ping、AP 被动观察，双端均要求 TX/RX
  complete、RK complete/irq 正增量及 error/timeout 零增量。脚本不清空 dmesg，
  避免与阶段六探针的增量证据采集冲突。
- 每次运行自动生成 `/tmp/pwl-stage6-boot-ROLE-时间戳.tar.gz` 和对应 SHA256，包含
  preflight、hostapd/wpa_supplicant、kernel、syslog、probe、接口/路由/邻居、模块
  哈希及 `/proc/rkcrypto` 状态。
- 默认保留脚本启动的 hostapd/wpa_supplicant，避免一端先退出导致另一端探针断链；
  `KEEP_SERVICES=0` 可在结束时停止。AP 可选 `ENABLE_NAT=1 WAN_IF=...` 加入临时
  PWL 单播网段到真实 WAN 的转发与 NAT 规则。
- 脚本通过 POSIX `sh -n` 和 shell 静态检查；已加入阶段六交付包并重建包内
  `SHA256SUMS`。
- 复核一份板端 STA 自动测试包时发现：preflight PASS，但 `wlan0` 最终未连接，
  wpa_supplicant 反复报告 `No suitable network found`，没有产生 TX/RX 或探针证据；
  原脚本在握手超时时只把原因打印到控制台，`summary.log` 可能为空。现增加
  `FAIL_REASON` 持久化，超时/启动失败也会写入 `result.log` 和压缩包。
- 根据现场要求，一键脚本不再创建或删除无线接口；AP、STA由现场预先以
  `iw phy phy0 interface add wlan0 type managed` 和 `ip link set wlan0 up` 创建，
  脚本只检查接口存在后继续 preflight、认证和探针。接口缺失时将明确原因写入
  `result.log`，不再只留下空摘要。

## 2026-07-16 阶段六 RK3568 异步 RX 主机实现

- 新增 `995-pwl-rk-async-rx.patch` 和 `pwl_rx.c/.h`，沿用阶段五精确
  `ofb-sm4-rk` 硬件 driver，禁止软件 fallback。
- RX 请求按 key 串行、64 帧有界排队；在 mac80211 decrypt handler 解析 Protected、
  PC/key id、PN 和密文，RK 完成后再次检查 PN，成功才更新 RX RSC、清除 Protected、
  移除 18 字节 PWL 头并进入 802.11 数据后处理链。
- PWL key 接口禁用 fast-RX，避免绕过异步硬件解密；删除 key/断连/RK 失败全部丢弃，
  不向协议栈交付密文。
- mac80211 增量编译返回 0，日志 `/tmp/pwl_stage6_mac80211_incremental8_20260716.log`；
  持久化补丁 dry-run 和合成树逐文件一致性检查通过。
- 双板联调前置脚本为 `doc/pwl_stage6_preflight.sh` 和 `doc/pwl_stage6_rx_probe.sh`；
  阶段六仍待 AP/STA 实机双向 ping、RX/TX 完成日志、RK 计数和异常包测试。
- 阶段六联调包：`bin/pwl_stage6_rk_async_tx_rx_20260716.tar.gz`，SHA256：
  `a231e5ad1bdfcc781113a55ec30b7ad719d84e4e36fbe3b9b77879470ce5c82b`。
- 修复 RK BSP 包与 OpenWrt `kmod-cryptodev` 的文件冲突：BSP 包现在只安装
  `rk3568_crypto_bsp.ko`，复用系统 `cryptodev.ko`；新版 IPK 已通过内容检查。
- clean build 后 IPK 内 `mac80211.ko` SHA256：
  `a229e139782c5e8f3374015a4767d8c1abb90fd1d8ecc98dd63dd87b760b7562`。

## 2026-07-16 阶段五RK3568异步单播TX主机实现完成

- 对照PDF 3.3.2和4.3.1纠正正式数据面：PC bit6=0、bit0为key id；STA/AP正式
  数据PN基值分别为`...5c36`/`...5c37`，每帧锁内先加2再永久占用。阶段四KAT由
  预置密钥式`PC=0x41 00`修正为正式PC，并加入`pn_step=2`检查。
- 新增`994-pwl-rk-async-tx.patch`和`pwl_tx.c/.h`。PWL key安装时只接受精确
  `ofb-sm4-rk`driver，验证16字节IV/block和setkey；不存在硬件backend时key安装
  fail closed，不回退`sm4-generic`。
- 每个pairwise key串行一个RK异步请求，其余进入64帧有界队列，保持PN和完成顺序并
  避免RK BSP共享tfm上下文的IV并发覆盖。完成回调直接把密文skb加入mac80211 pending
  队列，不重跑sequence/fragment/统计handler。
- RK v2长度处理统一使用bounce：小于64字节补到64，其他非块对齐长度补到16字节
  边界，只复制原长度密文。PN一经分配即使后续失败也不回退。
- 阶段五当前仅支持单个未分片单播MPDU；多fragment、无key、PN溢出、内存/队列/RK
  错误、断连和删key全部丢包。阶段九前组播/广播也因无group key而丢弃，禁止明文
  fallback；`0x88b4`仍为control-port并强制`DONT_ENCRYPT`。
- AP普通关联完成路径新增`PWL_STAGE4_PORT_GATE ... skipped open-network initial
  authorization`，从源头消除旧日志中的0.568 ms提前授权，而不是授权后再撤销；
  仍需新包板端日志确认严格零窗口。
- mac80211 clean build返回0，日志`/tmp/pwl_stage5_lifecycle_mac80211_build_20260716.log`；
  hostapd/wpa_supplicant clean build返回0，日志
  `/tmp/pwl_stage5_hostapd_build_20260716.log`。模块包含RK backend/submit/complete/drop
  标记，持久patch dry-run通过。
- 审计并修复异步回调生命周期：`tx_active` 在回调完成使用 key/tfm/request 前保持
  发布，删 key 等待 `tx_idle` 后才释放 tfm；实际调用 RK encrypt 时才计入 submit，
  stopping/队列失败均返回 `TX_DROP`，并修正正式 key id 和 skb network header 偏移。
- 探测脚本改为只分析本次 dmesg 增量，并要求 `/proc/rkcrypto` 的
  `complete_cnt`/`irq_cnt` 正增量且 `error_cnt`/`timeout_cnt` 不增长。
- IPK内`mac80211.ko` SHA256为`12bff3c3e1fe04fb20a4d83361687ed9ac5da8309085a3d9d89d48b21cbd3b33`。
- 测试包：`bin/pwl_stage5_rk_async_tx_20260716.tar.gz`，SHA256：
  `d64071831e605c20a2ec25cc67125bb4d66942fafd82b7e8580506f625d585c4`。
  包含双端IPK、RK kmod、preflight、握手采集和静态neighbor单播TX探针。
- 修改前备份：
  `codex_backups/pwl_stage5_rk_async_tx_20260716_prechange/prechange_files.tar.gz`，
  SHA256 `aa1338a77a5dc3dedec66fb76f790c515c87edcc5d186eed2d2a18689cca9734`；
  工作树补丁备份SHA256为`de267aa5b4b3b1c750fd2831f07492c0bcfdc684e8633eef9c5dae64a37b3a9b`。
- 当前状态是主机实现和编译完成、板端待验收，不能提前写成阶段五PASS。阶段六RX尚未
  实现，因此阶段五探针ping无回复属于预期。

## 2026-07-16 阶段四control-port复测通过（严格零窗口旧板结果）

- 最新AP/STA报告中阶段二、阶段三和阶段四端口门控结果全部PASS。
- `0x88b4`control-port修复生效：AP重新收到MIC=OK的MSG1和MSG3，AP/STA均发布
  模拟UKey并安装16字节OFB key，mac80211保持`software_only=1 driver_upload=0`。
- STA按200 ms drain顺序安装key后进入`CTRL-EVENT-CONNECTED`；两端结束时均DEL_KEY
  并出现`zeroize=1`。
- 未发现实际MIC失败、重放、装钥失败或driver上传；报告中的`mic_mismatch`仅为模块
  内置格式字符串。
- 严格性审计仍发现AP在关联路径先设置`authorized=1`，约0.568 ms后门控再设置为0；
  MSG3/key后才正式再次授权。功能门控通过，但严格“装钥前从未授权”仍需移除这次
  瞬时授权，之后才能宣布阶段四完全结束。

## 2026-07-16 补齐0x88b4第二道TX control-port检查

- 第二轮日志确认设备模块哈希与第一版修复完全一致，但AP仍收不到MSG1。
- 根因是mac80211在`ieee80211_build_hdr()`之后、队列实际发送前还有第二道未授权
  检查，只认可`IEEE80211_TX_CTRL_PORT_CTRL_PROTO`；第一版EtherType例外不足。
- 新补丁`993-pwl-88b4-control-port.patch`把`0x88b4`标记为control-port，并强制
  `DONT_ENCRYPT`，保证MSG1/2/3在端口关闭时通过且不被数据key处理。
- prepare及完整mac80211 compile返回0。修复包：
  `bin/pwl_stage4_88b4_controlport_fix_20260716.tar.gz`，SHA256：
  `2001ec03c979b57807ece975b5af0338abe6d373246bae8e1dc4f08fe94db8fb`。

## 2026-07-16 修复阶段四端口门控阻断0x88b4

- 首轮阶段四日志文件仍沿用stage3名称，但内容为阶段四版本，不影响分析。
- AP/STA均成功记录握手前端口关闭；STA三轮发送MSG1均返回成功，但AP的
  `0x88b4` socket一次也未收到，15秒后握手失败。原因是mac80211未授权端口默认
  只允许control-port/EAPOL，PWL握手本身也是数据帧，因而被门控误伤。
- mac80211 TX/RX未授权检查现只额外放行EtherType `0x88b4`；IP、ARP、DHCP和其他
  业务仍然阻断。补丁prepare和完整compile均返回0。
- 最小修复包：`bin/pwl_stage4_gate_88b4_fix_20260716.tar.gz`，SHA256：
  `2c2cac5a2bc41ff0cabe273d553fa85e5f4893a87d4ed37215a58f51954ae691`。
- 当前需两端更新mac80211并复测，验收要求MSG1/2/3恢复且阶段三、阶段四门控均PASS。

## 2026-07-16 阶段四 SM4-OFB 软件格式 KAT 主机实现完成

- 新增`992-pwl-ofb-format-kat.patch`，在mac80211中实现独立SM4-OFB-only软件
  格式层；尚未接入真实TX/RX，也未调用RK异步硬件。
- 格式固定为`PC(2) + PN(16) + ciphertext`，无MIC/CBC-MAC。KAT覆盖OpenSSL
  固定向量、1/15/16/17/31/32/64/1500/2304字节、加解密回环、不同PN密文差异、
  Protected位、PN递增、重放拒绝、错误PC和短帧拒绝。
- KAT在mac80211初始化时执行，失败会阻止模块加载；成功日志为
  `PWL_STAGE4_FORMAT_KAT PASS`。
- 收紧开放网络端口：AP关联后保持未授权，STA在启动PWL握手前关闭supplicant
  port；只有MSG3确认和OFB key安装成功后才重新授权，握手失败立即关闭。
- mac80211 clean build与hostapd/wpa clean build均返回0。日志：
  `/tmp/pwl_stage4_mac80211_build_20260716.log`、
  `/tmp/pwl_stage4_hostapd_build_20260716.log`。
- 板端包：`bin/pwl_stage4_ofb_format_kat_20260716.tar.gz`，SHA256：
  `d52ece757782f1be9f2bdd0bf54036093df644dab645c1007672a42c8d687591`。
- 实现快照：
  `codex_backups/pwl_stage4_ofb_format_kat_20260716/implemented_sources.tar.gz`，
  SHA256 `e6e527b0145443569267acb95579c9cf7ba90dc0eadd180a72887419047b9a8a`。
- 当前为主机编译完成、板端待验收；两端KAT和端口门控均PASS后阶段四完成。

## 2026-07-16 阶段三实机验收通过

- 新日志包：`doc/pwl-stage3-ap-logs.tar.gz`、
  `doc/pwl-stage3-sta-logs.tar.gz`。
- MSG3竞态修复生效：STA依次记录`MSG3 queued`、精确200 ms后
  `MSG3 drain complete`，之后才执行`NL80211_CMD_NEW_KEY`。
- AP收到94字节原始`0x88b4` MSG3，外层解密成功、MIC一致，解析到
  AuthConf=17字节和BRes=1字节；状态从`MSG2_SENT`进入`COMPLETED`。
- AP阶段二报告为PASS：`cached=1 ready=1`。AP阶段三报告为PASS：成功安装
  16字节OFB pairwise key，mac80211记录`iv_len=18 icv_len=0`、
  `software_only=1 driver_upload=0`。
- STA阶段三报告为PASS：`stage2_ready=1`、延迟和drain证据均为1，随后安装同一
  suite/key/seq并进入`CTRL-EVENT-CONNECTED`。
- 两端测试结束均执行DEL_KEY，并出现`PWL_STAGE3_KEY_FREE keyidx=0 zeroize=1`。
- 未发现实际运行中的MIC失败、重放、装钥失败、`driver_upload=1`或rtw88 key上传。
  报告中出现的`mic_mismatch`/`replay`文本仅为模块内置日志格式字符串。
- NL80211/mac80211阶段三装钥目标正式通过；下一阶段可以开始mac80211 OFB-only
  软件帧格式KAT。
- 另发现端口门控问题：当前`key_mgmt=NONE`使AP在MSG3前已设置
  `authorized=1`，STA也在三次握手前执行了一次supplicant port authorize。后续再次
  授权虽成功，但正式数据面启用前必须改为PWL握手完成且key安装成功后才开放端口，
  消除未装数据key期间的明文窗口。该问题不否定本轮MSG3和key安装验收结果。
- 文档修改前备份：
  `codex_backups/pwl_stage3_board_pass_20260716/prechange_docs.tar.gz`，SHA256：
  `c5ec221d7bc3bf20a32df1ca389a6291ba5e35bff30166f7e24036253b633305`。

## 2026-07-16 修复阶段三 MSG3 与 STA 装钥竞态

- 新板端日志确认认证、关联、MSG1和MSG2均成功；STA构造MSG3并由
  `l2_packet_send()`返回80，但AP的`0x88b4`接收socket只收到MSG1，状态停在
  `MSG2_SENT`，因此AP未发布阶段二材料、也未安装阶段三key。
- STA原流程在MSG3入队后约0.2 ms立即调用`NL80211_CMD_NEW_KEY`。
  `l2_packet_send()`只保证skb进入内核TX队列，不保证完成空口发送；新pairwise key
  可能被仍在队列中的MSG3选中，而AP必须收到MSG3后才能安装同一把key，形成竞态。
- 修复后STA先进入`MSG3_SENT`，通过eloop等待200 ms TX drain窗口，再安装16字节
  SM4-OFB key并进入`COMPLETED`。新握手、失败、deinit和清理路径均取消延迟回调。
- 新日志标记为`MSG3 queued; defer OFB key install delay_us=200000`和
  `MSG3 drain complete delay_us=200000; installing OFB key`。STA测试脚本将两项都纳入
  PASS条件，并拒绝运行不含修复标记的旧`wpa_supplicant`。
- hostapd/wpa clean build返回0：
  `/tmp/pwl_msg3_race_hostapd_build_20260716.log`；IPK内剥离后的`wpa_supplicant`
  已确认包含两条新标记。
- 最小升级包：`bin/pwl_stage3_msg3_fix_20260716.tar.gz`，SHA256：
  `2f1ff4920565b246064b5889ecbdad13c697a6405b96c99f32e512610e2679c3`。
- 修改前备份：`codex_backups/pwl_stage3_msg3_race_fix_20260716/prechange.tar.gz`，
  SHA256 `61323105bccbba1d33bd90f51a4f700fefcf244fee837fa9a3e6a849b54adaf8`；
  文档备份SHA256为
  `b074caafb707c55494e2f892249147ffc97ad0852dedee8217758a80492047e9`。
- 本项随后已由板端复测通过，详见上方“阶段三实机验收通过”。

## 2026-07-16 阶段三 NL80211 SM4-OFB 单播密钥安装

- 最终算法为OFB-only：保留suite数值`0x00e0fc01`，用户态/内核符号从
  `PWL_SM4_OFB_CMAC`改为`PWL_SM4_OFB`，key长度从32改为16，`icv_len=0`。
- STA在MSG3成功发送并发布阶段二材料后调用`wpa_drv_set_key()`；AP在MSG3
  AuthConf/BRes确认后调用`hostapd_drv_set_key()`。两端均安装pairwise key index 0、
  UnicastKey前16字节和16字节全零初始seq；安装失败则不进入完成/授权状态。
- cfg80211严格校验`key_len=16`、`seq_len=16`。mac80211分配PWL PN上下文，
  `iv_len=18`、`icv_len=0`，并在硬件加速入口直接返回，日志明确
  `software_only=1 driver_upload=0`，因此不会调用rtw88 `set_key`。
- STA deauth/disassoc/新握手/失败和AP删除STA/新MSG1/接口退出均发DEL_KEY；
  mac80211释放日志为`PWL_STAGE3_KEY_FREE ... zeroize=1`。
- hostapd/wpa clean build返回0：`/tmp/pwl_stage3_hostapd_build_20260716.log`。
  mac80211首轮因修改日志后hunk计数未同步导致patch malformed，修正计数后重试
  clean build返回0：`/tmp/pwl_stage3_mac80211_build_retry_20260716.log`。
- AP/STA测试脚本新增阶段三自动判定，必须同时看到用户态installed和内核
  `driver_upload=0`才PASS；两个脚本均通过`sh -n`。
- 测试包：`bin/pwl_stage3_nl80211_ofb_20260716.tar.gz`，SHA256：
  `887bee9d2b52dbbbd7b689f531657babbf832c1f05aa008a0a959d5ed2795666`。
- 修改前备份：
  `codex_backups/pwl_stage3_nl80211_ofb_20260716_101753/prechange_files.tar.gz`，
  SHA256 `fb4a07e2532400ea942f36b0153d45e4e9399137036916f7e4fe5f114ab492c5`；
  测试脚本备份：`codex_backups/pwl_stage3_test_scripts_20260716_102819/`。
- 当前为主机侧完成、板端待验收；本阶段没有实现正式数据帧加解密。

## 2026-07-15 修复 AP 阶段二日志采集脚本

- 根因确认在`doc/pwl_ap_auth_capture.sh`：旧脚本只执行`logread -f`，没有接管
  hostapd的stdout/stderr；当前自定义`wpa_printf(MSG_INFO)`未进入syslog，因此
  `pwl-ap-hostapd.log`只有普通认证/关联消息，看不到阶段二状态机。
- 新脚本要求指定或自动发现hostapd配置，先检查`/usr/sbin/hostapd`包含
  `PWL_STAGE2_AP_UKEY`，再以`hostapd -dd -t`前台方式启动并直接保存完整输出。
- syslog与hostapd stdout现在分开保存为`pwl-ap-syslog.log`和
  `pwl-ap-hostapd.log`；报告增加完整用户态日志和`AP STAGE2 UKEY`专节。
- 脚本自动检查`cached=1 ready=0`与`published ready=1`，报告明确给出PASS/FAIL。
- `sh -n`语法检查通过。分发包：
  `bin/pwl_stage2_ap_capture_fix_20260715.tar.gz`，SHA256：
  `7cab47619154025ea8ab7241d858722abda76489302c3f2ad29dd0fe5b466c66`。
- 修改前备份：`codex_backups/pwl_ap_capture_stage2_fix_20260715_182228/`。

## 2026-07-15 阶段二首轮板端日志：STA通过、AP证据缺失

- STA日志`doc/pwl-sta-auth.log`确认`PWL_GetSTAAuthConf ret=0`，解析长度为
  AuthConf=17、BRes=1、UnicastKey=32、BcastKey=32、GPN=16、SSIDKey=16；随后
  出现`PWL_STAGE2_STA_UKEY[wlan0] ... ready=1 fixed_test=1`，并进入
  `WPA_COMPLETED`。STA阶段二通过。
- AP的`doc/pwl-ap-hostapd.log`只有12行认证/关联记录；全部AP日志中均没有
  `PWL_STAGE2_AP_UKEY`、`PWL_GetAPAuthRes`、`PWL_HS_AP_MSG3`或AP状态机记录。
  因此只能确认Protected Auth/Assoc成功，不能确认AP模拟UKey缓存/MSG3确认/发布。
- 阶段二总状态保持“未完成”：需先确认AP运行的`/usr/sbin/hostapd`含
  `PWL_STAGE2_AP_UKEY`字符串，再用前台debug或完整stdout捕获AP的`cached`与
  `published ready=1`两行。
- 日志审计前备份：`codex_backups/pwl_stage2_board_log_audit_20260715_182010/`。

## 2026-07-15 阶段二模拟 UKey 输出保存实现

- 现场确认没有真实UKey，因此最终构建保持`PWL_FIXED_TEST_MODE=1`，不访问
  `/dev/sg0`；模拟材料只用于阶段二状态机和生命周期验证。
- 对照`doc/PWL消息格式V0.3r_副本.pdf`第6.6/6.7/6.8节核查三个`pwlwkf.h`副本。
  原AP桩只返回前4项或字段错位，STA AuthReq缺PMKIDList，common版STA AuthConf
  前两项Tag错误；现已统一为PDF规定的AP 7项、STA AuthConf 6项和STA AuthReq 7项。
- 主机桩检查结果：AP Tag/长度为
  `40/17 41/1 42/17 43/1 40/0 41/32 42/32`；STA为
  `40/17 41/1 42/32 43/32 40/16 41/16`。
- AP per-STA上下文保存预期AuthConf/BRes、UnicastKey/BcastKey；MSG3逐字节确认后
  才从`cached=1 ready=0`发布为`ready=1`。STA保存AuthConf/BRes、UnicastKey、
  BcastKey、GPN、SSIDKey，MSG3发送成功且长度校验通过后发布。
- 新握手、握手失败、STA deauth/disassoc、AP删除STA和进程退出均清零缓存；移除
  `PWL_GetAPAuthRes`原始输出hexdump，日志只保留字段长度和状态。
- 固定模拟模式最终clean build返回0；日志：
  `/tmp/pwl_stage2_release_build_20260715.log`。hostapd、hostapd-common和
  wpa-supplicant三个IPK均成功生成。
- 板端包：`bin/pwl_stage2_sim_ukey_20260715.tar.gz`，SHA256：
  `3e615df44c157df6917a1c857d935a0e7e206d77678f22be573d86d41c463a1f`。
- 修改前备份：
  `codex_backups/pwl_stage2_ukey_capture_20260715_173238/prechange_files.tar.gz`，
  SHA256 `e4466eb04aa293f7d90f273d85bf71832824c31b04792e898f79c64ef55b4c2a`。
- 当前状态：主机实现和编译通过，等待AP/STA板端都出现`PWL_STAGE2_* ready=1`后，
  才判定阶段二实机完成；尚未进入NL80211 key安装。

## 2026-07-15 RK3568 SM4-OFB 阶段一实机验收通过

- 实机日志：`doc/pwl-rkcrypto-ofb-kat.log`。
- 软件 SM4 官方向量通过；硬件后端明确为 `ofb-sm4-rk`。
- OFB长度 1/15/16/17/31/32/64/256/512/1500/2304 的加密、解密、原地处理和
  GmSSL软件交叉校验全部通过，证明64字节短帧 bounce-buffer 修正有效。
- PN/IV敏感性通过；RK计数为 `complete_delta=33`、`irq_delta=33`、
  `error_delta=0`，证明测试实际进入RK硬件且没有硬件错误。
- 最终结果为 `PWL RK3568 SM4-OFB KAT: PASS`。阶段一正式完成，允许进入阶段二
  真实UKey输出保存；后续数据帧算法继续严格限定为SM4-OFB-only。
- 本次写日志前备份：
  `codex_backups/pwl_ofb_kat_pass_20260715_172351/prechange_docs.tar.gz`，SHA256：
  `c338c0cfdc33af35d964cb4d48cd2858e519af406154dd64bb32c28e1dbb6f09`。

## 2026-07-15 阶段一收敛为 SM4-OFB-only

- 用户确认正式数据帧只要求并且必须使用 SM4-OFB；CBC-MAC 从阶段一 KAT 和后续
  数据加解密路径中移除，不再阻塞 OFB 验收。
- 根据首轮板端日志，RK硬件 OFB 在长度至少64字节时与 GmSSL 一致，小于64字节时
  返回成功但输出错误。`tools/pwl_rkcrypto_kat.c` 新增64字节 one-shot bounce buffer：
  短输入零扩展后交给 RK 硬件，只复制原始长度输出。该处理保持 OFB 密钥流前缀不变。
- 新 OFB-only KAT 仍覆盖 1/15/16/17/31/32/64/256/512/1500/2304 字节、加解密、
  原地处理、GmSSL交叉校验、`ofb-sm4-rk`身份和 `/proc/rkcrypto` 硬件计数。
- 交叉编译使用 `-Wall -Wextra -Werror`，返回码0。复测包：
  `bin/pwl_rkcrypto_ofb_kat_stage1_20260715.tar.gz`，SHA256：
  `e71d3c3df65ce158eb096c77f56eef813c49162f189c37ab6c09a4d4d6b5338a`。
- 修改前备份：`codex_backups/pwl_ofb_only_stage1_20260715_171528/prechange.tar.gz`，
  SHA256 `0fe32c079c349e3f78d4f008ee93e20fa91030a92747e329145de731249dcd95`。
- 安全边界：OFB只保证保密性，不能检测主动篡改；同一key下PN/IV绝不能重复。

## 2026-07-15 阶段一板端 KAT 日志分析：未通过

- 板端日志：`doc/pwl-rkcrypto-kat.log`。
- 硬件 OFB 后端识别正确：`ofb(sm4) driver=ofb-sm4-rk`；长度 64/256/512/1500/2304 的
  加解密、原地加密全部通过，`complete_delta=21`、`irq_delta=21`、`error_delta=0`，
  证明确实调用了 RK 硬件。
- OFB 长度 1/15/16/17/31/32 全部失败，返回码为 0 但输出与 GmSSL 不一致。结合
  `rk_crypto_v2_skcipher.c` 的 `align_size=64` 和 OFB `round_up()` 逻辑，当前驱动对
  小于 64 字节的 OFB 请求存在尾部/长度处理问题；在修复前不能用于任意长度正式数据帧。
- 所有 CBC-MAC 长度均返回 `0xf0000003`（`RK_CRYPTO_ERR_NOT_SUPPORTED`）。当前板端
  cryptodev 没有提供可用的 `cbcmac-sm4-rk` 会话/驱动路径，之前修复的用户态输出长度
  缺陷并不能替代内核 CBC-MAC 实现。因此阶段一不能判定 PASS，暂不进入阶段二。
- 已确认的通过项不能掩盖失败项：官方 SM4 软件向量通过、RK OFB 大块路径通过、
  PN/IV 敏感性通过，但最终行是 `PWL RK3568 SM4 KAT: FAIL`。
- 下一步必须先修复/验证两项：① RK v2 OFB 对 1..63 字节的正确截断和 IV 状态更新；
  ② 在 cryptodev/ RK crypto 驱动注册真正可用的 SM4 CBC-MAC，或明确改用硬件支持的
  AEAD/MAC组合并重新定义 PWL 数据帧格式。修复后重新编译 kmod、librkcrypto 和 KAT。

## 2026-07-15 阶段一 RK3568 SM4 硬件 KAT 工具完成

- 新增 `tools/pwl_rkcrypto_kat.c`，以 GmSSL 作为软件参考，以 librkcrypto
  作为 RK3568 硬件路径；默认必须识别 `/proc/crypto` 中的 `*-rk` 驱动并看到
  `/proc/rkcrypto` 完成/中断计数增加，避免软件 fallback 被误判成硬件通过。
- 覆盖 SM4 官方单块向量、SM4-OFB 软件交叉校验/解密/原地加密/IV敏感性，
  以及 SM4-CBC-MAC 软件交叉校验和篡改敏感性；长度为
  1/15/16/17/31/32/64/256/512/1500/2304。
- 发现并修复 `doc/crypto/rkcrypto-1.0.0/src/rkcrypto_core.c` 中
  `rk_get_hash_len()` 缺少 CMAC/CBC-MAC 长度映射的问题。缺陷会使
  `rk_hash_final()` 对 SM4-CBC-MAC 向调用者复制零字节；现统一返回16字节。
- librkcrypto 清理、编译和打包返回码均为0；KAT 使用 AArch64 musl 工具链和
  `-Wall -Wextra -Werror` 编译返回码为0。ELF依赖为 `librkcrypto.so.1`、
  `libgmssl.so.3`、`libgcc_s.so.1` 和 `libc.so`。
- 板端包：`bin/pwl_rkcrypto_kat_stage1_20260715.tar.gz`，SHA256：
  `6f4278f630e7e3ac42aa20fd3e0b12449492a71f0450903b6ecc45246b3e49a5`。
  包含 KAT、更新后的 rkcrypto1 IPK、匹配 6.12.38 的 RK crypto/cryptodev
  kmod、SHA256SUMS 和板端验收 README。
- 修改前备份：
  `codex_backups/pwl_rkcrypto_kat_stage1_20260715_165500/prechange.tar.gz`
  （SHA256 `c5892bc8a021c29119dffaac0183acf0ca1eeb2b04adaa5d37f89de4902146b9`）
  及 `rkcrypto_cbcmac_prechange.tar.gz`（SHA256
  `7c1db1247fbfec282e783bae7a8a841d83e66b68cd0c39765c11727b33f52808`）。
- 当前环境没有 RK3568 或 qemu-aarch64，因此本轮只确认源码、库、ELF和IPK构建；
  阶段一最终完成条件仍是板端输出 `PWL RK3568 SM4 KAT: PASS`。

## 2026-07-15 固化 RK3568 正式数据帧详细实施计划

- 新增文档：`doc/pwl_data_frame_rk3568_implementation_plan_20260715.md`。
- 文档详细拆解 RK硬件KAT、真实UKey输出保存、NL80211 key安装、mac80211
  格式KAT、RK异步TX/RX、静态IP、重放/MIC异常、BcastKey/GPN、DHCP、性能和
  长稳共11个阶段，包含实现边界、代码落点、失败策略和验收条件。
- 明确正式业务数据帧使用mac80211内核Crypto API调用RK3568硬件；
  `librkcrypto_test`作为用户态KAT/API参考，不让hostapd/wpa_supplicant逐包处理
  普通IP/ARP/DHCP业务帧。
- 本轮只新增计划文档，不修改hostapd、wpa_supplicant、mac80211、cfg80211
  功能代码。修改前日志备份：`codex_backups/pwl_rkcrypto_plan_doc_20260715_164500/`，
  备份包SHA256：
  `826c1aa9421fa36256679db789a8d73b9d992876ba1b4f3376b479ecd69fced3`。

## 2026-07-15 PWL 数据帧 RK3568 改造前完整基线备份

### 目的

- 在开始正式数据帧 SM4-OFB/CBC-MAC、PN/RSC 和 RK3568 异步 crypto
  改造前，冻结当前已通过 RTL8822CE Protected Authentication、Protected
  Association 和 STA侧 MSG1/MSG2/MSG3 的完整代码基线。
- 本轮只创建备份和说明，不修改 hostapd、wpa_supplicant、mac80211、cfg80211
  功能代码。

### 备份范围

- 持久源码：`package/network/services/hostapd/`、`package/kernel/mac80211/`、
  `.config`、PWL PDF、数据面计划、设计文档和开发日志，共 620 个归档条目。
- 当前有效展开源码：hostapd/wpa_supplicant 完整构建树，共 3802 个归档条目；
  mac80211/cfg80211 `backports-6.6.15` 完整构建树，共 3878 个归档条目。
- Linux 6.12.38 原生 `net/mac80211`、`net/wireless` 和无线公共头文件参考树。
- 当前 hostapd、wpa-supplicant、kmod-mac80211、kmod-cfg80211 四个 IPK。
- Git基线：`f770fa81a150101c445ab54f7188f94819f9db3d`；dirty状态、文件清单、
  OpenWrt配置和各层SHA256均保存在 `metadata/`。

### 产物与校验

- 备份目录：`codex_backups/pwl_data_crypto_baseline_20260715_163640/`。
- 外层完整包：
  `codex_backups/pwl_data_crypto_baseline_20260715_163640.tar.gz`，SHA256：
  `27cd7560a0bfb33b2a1fd8831df6fd5866928660db2bbccd56018b06d5adbdb8`。
- 五个分层归档均通过 `tar -tzf` 完整性检查和 `sha256sum -c`；四个 IPK
  均通过独立SHA256复验。恢复说明见备份目录中的 `README.md`。

## 2026-07-15 为 RK3568 镜像加入 RTL8822CE 驱动与固件

### 目标与边界

- 新网卡为 Realtek RTL8822CE，PCI ID由当前 `rtw88` 源码支持
  `10ec:c822` 和 `10ec:c82f`。
- 只增加 RTL8822CE 的 `rtw88` 驱动、依赖和固件，不修改既有 PWL协议、
  hostapd/wpa_supplicant、mac80211 custom-auth 或 ath11k 补丁。
- ath11k/QCNFA765 和 rtw89/RTL8852CE 配置继续保留，便于换卡回退和对照。

### 配置

- `.config` 新启用：
  - `CONFIG_PACKAGE_rtl8822ce-firmware=y`
  - `CONFIG_PACKAGE_kmod-rtw88-8822ce=y`
- `make defconfig` 自动补齐：
  - `CONFIG_PACKAGE_kmod-rtw88=y`
  - `CONFIG_PACKAGE_kmod-rtw88-pci=y`
  - `CONFIG_PACKAGE_kmod-rtw88-8822c=y`
- `make defconfig` 返回码：`0`；日志：
  `/tmp/rtl8822ce_defconfig_20260715.log`。

### 修改和备份

- 修改文件：`.config`、`doc/log.md`。
- 修改前备份：`codex_backups/rtl8822ce_driver_20260715_105438/`。
- `prechange_files.tar.gz` SHA256：
  `ecd4a9d4f2c4ef112de90acae3edf1376e5ee666f450cba181fe636efe964e03`。
- 备份包含修改前 `.config`、`doc/log.md`、SHA256和 prechange diff。

### 编译验证

- RTL8822CE 固件包编译返回码：`0`；日志：
  `/tmp/rtl8822ce_linux_firmware_build_20260715.log`。
- mac80211/rtw88 编译返回码：`0`；日志：
  `/tmp/rtl8822ce_mac80211_build_20260715.log`。
- rockchip/armv8 全量镜像编译返回码：`0`；日志：
  `/tmp/rtl8822ce_full_image_build_20260715.log`。
- `rtw88_8822ce.ko` vermagic为
  `6.12.38 SMP mod_unload aarch64`，依赖
  `rtw88_pci,rtw88_8822c,compat`。
- 最终 rootfs 已包含：
  - `/lib/modules/6.12.38/rtw88_core.ko`
  - `/lib/modules/6.12.38/rtw88_pci.ko`
  - `/lib/modules/6.12.38/rtw88_8822c.ko`
  - `/lib/modules/6.12.38/rtw88_8822ce.ko`
  - `/lib/firmware/rtw88/rtw8822c_fw.bin`
  - `/lib/firmware/rtw88/rtw8822c_wow_fw.bin`
- `/etc/modules.d/` 已生成 `rtw88`、`rtw88-pci`、`rtw88-8822c`、
  `rtw88-8822ce` 自动加载项。

### 发布产物

- 无需刷整机镜像的离线驱动目录：
  `bin/rtl8822ce_driver_only_6.12.38_20260715/`，包含 4 个 `rtw88`
  内核模块 IPK、1 个 RTL8822CE 固件 IPK、安装说明和 SHA256SUMS。
- 离线驱动压缩包：
  `bin/rtl8822ce_driver_only_6.12.38_20260715.tar.gz`，SHA256
  `51385fa875e63eafec7a940b90062bc9ef204029e72941dfb82218872ed9a7ff`。
- 驱动包要求设备 kernel ABI严格等于
  `6.12.38-1-05010e51be2eb9670e3a324b374fdb95`；不允许使用
  `--force-depends` 跨 ABI安装。
- `kmod-rtw88` SHA256：
  `1630033722eabfd7e98b9801879c587ac798519f08196ac8b711e143a47077a2`。
- `kmod-rtw88-pci` SHA256：
  `b449a572beeadf783d53bcdae4c3e0611b2d3933c523e70af88183647831ec0b`。
- `kmod-rtw88-8822c` SHA256：
  `a99ee96efe2e88b7e8ed0a10a03b6ea025f89a7b103209f191f852d172164930`。
- `kmod-rtw88-8822ce` SHA256：
  `b4755bff34d73f645c56f9b482dd9e47dac9f0d5144b5de189dddc24484a1c13`。
- `rtl8822ce-firmware` SHA256：
  `7f0816a094a2b6d244cbdf73c91f56d5ed6458751cf113310bfba951955da217`。
- 新 squashfs 镜像：
  `bin/targets/rockchip/armv8/openwrt-rockchip-armv8-lyt_t68m-squashfs-sysupgrade.img.gz`，
  SHA256 `a4a4db83f3174e9bb243d9c3f68d68c71894e29eb67dde2354d1395156f83503`。
- 新 ext4 镜像：
  `bin/targets/rockchip/armv8/openwrt-rockchip-armv8-lyt_t68m-ext4-sysupgrade.img.gz`，
  SHA256 `5798df73faacb7b1bfb3293e2e3ea81b9c63bc72444e6cc521ee6ae0fb992a37`。
- 两个新镜像生成时间分别为 2026-07-15 11:02:40 和 11:02:49；目录中
  6月生成的未压缩 `.img` 是旧产物，不用于本轮刷写。

### 现场验证

- 为最小化现场抓包依赖，使用一次性 `CONFIG_PACKAGE_tcpdump=y` 构建
  `tcpdump_4.9.3-4_aarch64_generic.ipk`，返回码 `0`；没有把 tcpdump写入
  最终镜像 `.config`。构建日志：
  `/tmp/rtl8822ce_tcpdump_build_20260715.log`。
- 离线抓包工具包：
  `bin/rtl8822ce_capture_tools_aarch64_20260715.tar.gz`，包含 `libpcap1` 和
  `tcpdump`，SHA256
  `ed65ee9dc650225ea4944bb50d19da720ea4e94475b4a38c649e8859e3de1836`。
- 新增最小 Raw TX 空口对测工具：
  `tools/rtl8822ce_raw_tx_test.c`。它通过 monitor接口发送 source MAC
  `02:11:22:33:44:55` 的广播 Probe Request，不发送
  Deauthentication/Disassociation；由第二台同信道设备抓包确认是否真正上空口。
- 按现场复测要求，工具已改为连续发送 5 次完全相同的自定义帧：SSID 固定为
  `RTL8822-IDENTICAL-5X`，Sequence Control 固定为 `0x0450`，并增加 local OUI
  `02:11:22`、type `1`、内容 `RAW-SAME5X` 的 Vendor IE。发送数组声明为
  `const`，循环不修改任何字节；radiotap 设置 `TX_FLAGS/NOSEQ`，防止 mac80211
  自动改写序列号。接收 radiotap 内的 TSFT/RSSI 是接收元数据，不属于所比较的
  802.11 帧，逐字节核对时应跳过接收 radiotap。
- aarch64 测试二进制：
  `bin/rtl8822ce_raw_tx_test_20260715/rtl8822ce_raw_tx_test`，SHA256
  `2be79ac80368d0ab08cd989f5643d1154d78b8c295c4be214f10fa588354020e`；
  源码 SHA256
  `90606c31267ca58bdeda35817715625ec1ceb964c024357de5f5888eb48c8ece`。
  交叉编译使用 `-Wall -Wextra -Werror`，返回码 `0`，日志：
  `/tmp/rtl8822ce_raw_tx_identical5_build_20260715.log`。
- 测试工具压缩包：`bin/rtl8822ce_raw_tx_test_20260715.tar.gz`，SHA256
  `495f31ca1f956b0212f77442f02e44c315e2067d3ab935fe0fe273e9297a3e77`。
  本次修改前备份：`codex_backups/rtl8822ce_raw_tx_20260715_identical5/`，
  备份包 SHA256
  `92e684b5b707a9229be8e0f4c1243ef26dd042c51dfcd5df851f7f73bb4f0460`。
- 初版工具的双机空口实测通过：两台相同 RTL8822CE 均固定在信道 36（5180 MHz），
  设备 A 通过 monitor 接口注入 5 个 Probe Request，设备 B 精确收到 5 个。
  接收帧速率均为 6.0 Mb/s，source MAC 均为 `02:11:22:33:44:55`，SSID 均为
  `RTL8822-RAW`；Sequence Control 依次为 `0x0000、0x0010、0x0020、0x0030、0x0040`，
  各帧 FCS 不同，并能看到双天线 RSSI。
- 设备 B 收到的 radiotap 头长度为 `0x26`（38 字节），与发送工具构造的 9 字节
  radiotap 头不同，排除发送端本地回环，确认帧确实经过 RTL8822CE 发射并从空口接收。
  结论：当前 `rtw88/rtw_8822ce` 驱动的 monitor RX 和 radiotap Raw TX 注入均可用；
  这证明底层原始收发能力，但 PWL Protected Authentication 完整流程仍需单独对测。
- 本次补记前备份：
  `codex_backups/rtl8822ce_raw_tx_runtime_success_20260715_151531/`。
- 新增 Protected Raw 透传模拟工具：
  `tools/rtl8822ce_protected_raw_tx_test.c`。它构造 `fc=0x40b0`
  （空口字节 `b0 40`）的 Authentication 帧，固定携带 `PC=40 00`、
  `PN=10 11 ... 1f`、32 字节模拟 CipherBody
  `PWL-PROTECTED-CIPHER-RAW-TEST01!` 和 `MIC=a0 a1 ... af`。载荷仅用于
  检查 Protected 位和字节保持，不具备有效 PWL 密码学含义。
- 本地主机 `--dump` 模拟解析通过：包长 102 字节、发送 radiotap 长 12 字节、
  MAC 帧长 90 字节、`fc=0x40b0 protected=1`；日志：
  `/tmp/rtl8822ce_protected_raw_sim_20260715.log`。AArch64 musl 交叉编译使用
  `-Wall -Wextra -Werror`，返回码 `0`；构建日志：
  `/tmp/rtl8822ce_protected_raw_build_20260715.log`。
- Protected Raw 工具二进制 SHA256：
  `e41e3562e6bf1dde51ddb21ef45e10e0247db1d340df885709d534b09c3e0c87`；
  工具包 `bin/rtl8822ce_protected_raw_tx_test_20260715.tar.gz` SHA256：
  `dc5e9772e9ffbe0a729cc3b20c866967ddff35d75786ea85ba065c01ec0b96a0`。
  修改前备份：`codex_backups/rtl8822ce_protected_raw_sim_20260715/`，
  备份包 SHA256：
  `c9657db34e25026c4891bb5d1f6e91ba5f79c9b2e23ae6499d0ae4ee7e225de2`。
- Protected Raw 双机空口实测通过：设备 B 收到 5 个 source MAC
  `02:11:22:33:44:66` 的 Authentication 帧，5 帧均保持空口 Frame Control
  字节 `b0 40`（`fc=0x40b0, Protected=1`）、`PC=40 00`、固定 PN
  `10 11 ... 1f`、32 字节模拟 CipherBody
  `PWL-PROTECTED-CIPHER-RAW-TEST01!` 和固定模拟 MIC `a0 a1 ... af`。
- rtw88 将 5 帧 Sequence Control 自动分配为 `40 01、50 01、60 01、70 01、80 01`，
  因而硬件计算的 FCS 分别不同；这不影响 Protected 位和 PWL 载荷透传结论。
  `tcpdump` 的 `IV/Pad/KeyID` 文本是其按标准 WEP 格式解释未知 Protected 载荷，
  不代表 PC/PN/CipherBody/MIC 被驱动改写。
- 结论：RTL8822CE/rtw88 的 monitor Raw TX 与 monitor RX 能保持
  `Protected=1` 和完整 PWL-like 载荷。该结果尚不替代正式
  `wlan0 + wpa_supplicant/hostapd + mac80211 custom-auth` 的真实密钥、MIC、
  replay 和解密对测。本次补记前备份：
  `codex_backups/rtl8822ce_protected_raw_runtime_success_20260715/`，备份包 SHA256
  `62036e152dac7e34f8b80d9dc48eb0b6972c328c9428161ff7670691e643cce1`。
- 刷写新 `*.img.gz` 后，`lspci -nnk` 应看到 `10ec:c822` 或
  `10ec:c82f`，驱动为 `rtw_8822ce`；`dmesg` 不应出现
  `failed to load rtw88/rtw8822c_fw.bin`。
- `lsmod | grep rtw88` 应包含 core、pci、8822c、8822ce；`iw phy` 应注册
  新 wiphy。
- 普通扫描通过后再创建 `mon0` 验证 monitor；PWL认证重点检查 AP收到的
  Authentication帧是否保持 `fc=0x40b0 protected=1`。

## 2026-07-14 ath11k 对 RK3568 软件保护 PWL管理帧保持透传

### 新日志定位

- STA 已加载上一版正确 `mac80211.ko`，发送路径在交给网卡前记录 `AuthReq fc=0x40b0 protected_bit=1`，帧长 77，PN按 `01、03、05...17` 递增且多数 TX status `acked=1`。
- AP 也加载同一版 `mac80211.ko`，但 custom RX hook 收到同一 77 字节帧时 Frame Control 已变为 `fc=0x00b0/0x08b0 protected=0`，随后被严格检查以 `protected_bit_missing` 丢弃，未交给 hostapd，因此 STA只能认证超时。
- ath11k `ath11k_dp_rx_h_mpdu()` 在固件报告 `enctype != OPEN && is_decrypted` 时设置标准硬件解密 flags，并在 raw/native-wifi undecap 后主动清除 `IEEE80211_FCTL_PROTECTED`。PWL帧的 PC/PN/密文/MIC仍完整存在，说明它被误归类为标准硬件已解密帧，而实际 PWL解密应由 RK3568内的 custom mac80211软件路径完成。

### 架构边界

- 按现场确认：ath11k只负责网卡收发透传，不承担 PWL SM4、MIC、PN或 replay；PWL加解密全部在 RK3568 host 的 mac80211 custom-auth路径完成。
- 不在 custom RX层放宽 `Protected=1` 要求，也不接受真正的 Protected=0 PWL空口帧；修复点前移到 ath11k RX硬件解密归一化判断，保证交给 mac80211的字节和 Frame Control保持空口语义。

### 修复实现

- ath11k RX新增严格识别：仅处理 `Protected=1`、subtype 为 Authentication/Association/Reassociation Request/Response、且 24 字节管理帧头后的两字节 PC为 `40 00` 的帧。
- 命中后将该帧标记为 `pwl_sw_crypto`，不采信固件的标准 `is_decrypted` 结果，不设置 `RX_FLAG_DECRYPTED/IV_STRIPPED/PN_VALIDATED`，也不执行 ath11k 的 Protected位清除；raw undecap仍只移除物理层 FCS，然后把原始 `MAC Header || PC || PN || CipherBody || MIC` 交给 mac80211。
- 未命中的普通 WPA/WPA2/WPA3、标准硬件解密帧及其他管理/数据帧继续使用原 ath11k逻辑，不改变网卡标准加解密行为。
- 新增现场标记：`[CUSTOM_AUTH][ATH11K_RX] software crypto passthrough fc=... enctype=... len=...`。随后 custom RX必须看到 `protected=1`，再执行 RK3568软件解密、MIC、PN/replay和 trigger检查。

### 修改文件

- `package/kernel/mac80211/patches/subsys/991-pwl-custom-auth-mgmt-tx-rx.patch`
- `doc/log.md`

### 备份

- 目录：`../wxtcode_backup/pwl_rx_protected_normalization_20260714_161937/`。
- 压缩包：`../wxtcode_backup/pwl_rx_protected_normalization_20260714_161937.tar.gz`。
- SHA256：`537a6dcafb99db8718dcd85a9b60cdb2989ec2528a43c38a8cb8169f569bb980`。

### 构建验证

- 新补丁在还原后的干净 backports 源上 dry-run 返回 0，包含 ath11k `dp_rx.c` hunk。
- `make package/kernel/mac80211/clean V=s` 和 `make package/kernel/mac80211/compile V=s -j$(nproc)` 均返回 0；日志 `/tmp/pwl_ath11k_sw_crypto_passthrough_mac80211_20260714.log`。
- `dp_rx.c` 没有新增 warning/error；`strings` 已确认打包后的 `ath11k.ko` 包含 `ATH11K_RX software crypto passthrough` 标记。
- 新 `kmod-ath11k`：`bin/targets/rockchip/armv8/packages/kmod-ath11k_6.12.38+6.6.15-1_aarch64_generic.ipk`，SHA256 `f2461f16bd9eb903dfaa80d9bb21833ff33c97efd24dcd84e0866f9fc92e2b1d`。
- IPK内 `/lib/modules/6.12.38/ath11k.ko` SHA256：`2e0fe1b27dff6241fb9296e0528cc34eb92711186adb1d0b14e9d1479b82d541`。
- `mac80211.ko` 未再改变，仍为 SHA256 `465451e19bfd69b237044ae33e83375ed8589d50bbd777e9e94e2dc2c7ce25de`；wpa_supplicant 本轮也未修改。

### 现场验证

- AP、STA都安装新 `kmod-ath11k` 并重启，确保内存中的 ath11k core已替换；不需要再次安装 wpa_supplicant，`kmod-ath11k-pci` 本轮也没有代码变化。
- 两端重启后校验 `/lib/modules/6.12.38/ath11k.ko` SHA256必须为 `2e0fe1b27dff6241fb9296e0528cc34eb92711186adb1d0b14e9d1479b82d541`。
- AP收到 AuthReq 应依次看到 `ATH11K_RX software crypto passthrough fc=0x40b0`、custom RX `protected=1`、`restored ... pn_low=0x01`；不允许再出现 `protected_bit_missing`。
- STA收到 AuthResp也应走同一透传路径；认证成功后继续验证双SSID关联：AssocReq `fc=0x4000`、AP恢复真实 `pw2g`、AssocResp `status_code=0`、`CTRL-EVENT-CONNECTED` 和 `0x88B4 MSG1`。

## 2026-07-14 分离关联查找 SSID 与空口 SSID并修正 Protected 位

### 问题确认

- 新 STA 日志已经收到 `Authentication Response status_code=0`，说明管理帧 PN/replay 修复生效，认证阶段已经通过。
- Association 阶段将真实 SSID `pw2g` 直接放入 `NL80211_ATTR_SSID` 后，cfg80211 返回 `-ENOENT`；原因是内核扫描缓存中的 PWL BSS 仍按 Beacon 的空标准 SSID建立索引。
- Linux 当前同一个 Association SSID既用于 cfg80211 查找 BSS，又被 mac80211用于构造标准 Association Request SSID IE：使用空 SSID能查到 BSS但 AP 解密后拒绝 `unknown SSID ''`，使用真实 SSID则在 STA 本地查找失败、帧根本不会发送。

### PDF 与参考流程

- 协议依据仅使用 `doc/PWL消息格式V0.3r_副本.pdf`：4.1.5 要求 Association Request 保留标准关联请求信息并按 3.1 全帧体保护；5.1.4 要求 PWL_OPEN Association Request 携带 RSNE，没有清空标准 SSID IE 的要求。
- 3.1 和 4.3.1 要求空口结构为 `MAC Header || PC || PN || Cipher FrameBody || MIC || FCS`，全帧加密前必须将 Frame Control bit 14 `Protected Frame` 置 1；当前发送 PC 保持文档兼容要求的两字节 `40 00`，FCS由硬件更新。
- `wxtcode` 只作为调用顺序参考：用户态继续通过标准 `wpa_drv_associate()` 进入 cfg80211/mac80211，真实 SSID在 mac80211标准关联帧构造阶段注入，不在加密后的 skb 中后期拼接。

### 修复实现

- 用户态新增独立的 Association air-SSID vendor context：固定 40 字节 payload 为 `version(1) || ssid_len(1) || BSSID(6) || SSID(32)`；命令 `00:90:4c/0x0003` 设置，`0x0004` 清除。
- PWL Association 前，STA 先把目标 BSSID和真实 SSID下发给 mac80211，再将 `params.ssid_len` 临时置 0，只让 `NL80211_CMD_ASSOCIATE` 命中 cfg80211中的隐藏 BSS。
- mac80211在 `ieee80211_mgd_assoc()` 中按 BSSID一次性消费真实 SSID上下文，用它填充 `assoc_data->ssid`；后续标准 `ieee80211_send_assoc()` 生成真实 `SSID IE = 00 04 70 77 32 67`。上下文缺失时普通 WLAN继续使用原 BSS SSID，上下文 BSSID不匹配时清除并拒绝关联，禁止错误地发送空 PWL关联帧。
- vendor context 设置要求 management key 已安装；新 key、management context clear、接口初始化和显式 air-SSID clear 都会清除残留关联上下文。`wpa_drv_associate()` 本地失败时用户态立即执行 clear，避免 `-ENOENT` 等失败留下旧上下文。
- TX 在分配 PN 和计算 MIC 前将 `Protected Frame` 置 1；MIC 头预处理也强制该位为 1。RX 识别到 PWL PC 后要求 Protected 位必须为 1，否则以 `protected_bit_missing` 拒绝；解密、MIC、replay 和 trigger 检查通过后再清除该位，将标准明文管理帧交给 hostapd/wpa_supplicant。
- PN生命周期没有改动：SSID context 不分配 PN，只有真正进入 TX 加密才消费 PN；正常首轮仍应为 STA AuthReq=N、AP AuthResp=N+1、STA AssocReq=N+2、AP AssocResp=N+3，同方向步长为 2。

### 空口帧结构

- Authentication/Association 全保护帧：`MAC Header(Protected=1) || PC(40 00) || PN(16) || SM4-OFB(完整标准 FrameBody + encrypted trigger) || MIC(16) || FCS`。
- Association Request 的加密前 FrameBody 由 mac80211标准路径构造，包含 Capability、Listen Interval、真实 SSID IE、RSNE及其余标准关联 IE；不是 `空 SSID + 密文外补 SSID`，也不会让 AP放宽空 SSID校验。
- MIC继续覆盖 PDF 规定的预处理 MAC Header、PC、PN和加密前完整 FrameBody；Protected 位在 TX/RX两端参与一致的头预处理。

### 修改文件

- `package/network/services/hostapd/src/src/common/custom_auth_defs.h`
- `package/network/services/hostapd/src/wpa_supplicant/sme.c`
- `package/kernel/mac80211/patches/subsys/991-pwl-custom-auth-mgmt-tx-rx.patch`
- `doc/log.md`

### 备份

- 目录：`../wxtcode_backup/pwl_assoc_ssid_split_protected_20260714_153637/`。
- 压缩包：`../wxtcode_backup/pwl_assoc_ssid_split_protected_20260714_153637.tar.gz`。
- SHA256：`21ac8b6e869865e934815868531c632f32bda59bf53aaa569bfeb912d6e19e6e`。

### 构建验证

- 新 mac80211 补丁已在还原旧补丁后的干净 backports 源上执行 dry-run，返回码 0；同时合并了旧补丁中两个相互依赖的 `tx.c` hunk，发送逻辑不变。
- `make package/kernel/mac80211/clean V=s` 和 `make package/kernel/mac80211/compile V=s -j$(nproc)` 均返回 0；日志 `/tmp/pwl_assoc_ssid_split_mac80211_20260714.log`。
- `make package/network/services/hostapd/clean V=s` 和 `make package/network/services/hostapd/compile V=s -j$(nproc)` 均返回 0；日志 `/tmp/pwl_assoc_ssid_split_hostapd_20260714.log`。
- kmod IPK：`bin/targets/rockchip/armv8/packages/kmod-mac80211_6.12.38+6.6.15-1_aarch64_generic.ipk`，SHA256 `ef8120afc0ad7df457c81bf6ebad9d46149066ba652a13ef5375a8ffc3167503`。
- IPK内 `/lib/modules/6.12.38/mac80211.ko` SHA256：`465451e19bfd69b237044ae33e83375ed8589d50bbd777e9e94e2dc2c7ce25de`。
- wpa-supplicant IPK：`bin/packages/aarch64_generic/base/wpa-supplicant_2023-06-22-599d00be-1.2_aarch64_generic.ipk`，SHA256 `e8975e30964194fb755643e84be9d3c16b0df038f4c6401adedd78144ea99602`。
- IPK内 `/usr/sbin/wpa_supplicant` SHA256：`c9e0ec9b4ff7bb7056e7a778ee60f00241a9e52c8b3f7c65203c02970101389f`。
- `strings` 已确认模块包含 `ASSOC_SSID set/consumed`、`protected_bit=1`、`protected_bit_missing`，wpa_supplicant 包含 `lookup_ssid_len=0 air_ssid_len` 和 context set/clear 标记。
- 编译警告均为既有 `sm4_ofb_encrypt` 声明、PWL格式类型、BSS const 和构建工具 warning，本轮新增的 `sme.c`、`custom_auth_mgmt.c`、`mlme.c` 没有 error 或新增 warning。

### 部署与现场验证

- Protected 位变更影响 AP发送 Authentication/Association Response，因此 AP和 STA 都必须安装本轮同一个 `kmod-mac80211` 并重启；只更新 STA会被新 STA以 `protected_bit_missing` 拒绝旧 AP的 Protected=0 响应。
- 仅 STA安装新 `wpa-supplicant` 包；AP hostapd 本轮没有修改。安装后如果不重启 STA，至少必须重启 wpa_supplicant，但由于同时更换 kmod，建议直接重启 STA。
- STA 应依次看到：认证 `status_code=0`、`ASSOC_SSID set`、`lookup_ssid_len=0 air_ssid_len=4`、内核 `ASSOC_SSID consumed`、AssocReq TX `fc=0x4000 protected_bit=1`。
- AP 应看到 AssocReq RX `protected=1`、恢复后的标准 AssocReq SSID为 `pw2g`，不得再出现 `unknown SSID ''`；AssocResp 应为 `status_code=0`。
- STA 收到 AssocResp 后应进入 `CTRL-EVENT-CONNECTED`，随后确认 `pw_hs_start()` 和 EtherType `0x88B4` MSG1。代码和构建已完成，关联成功与 MSG1仍需部署后的新 AP/STA七日志现场确认。

## 2026-07-14 按 PDF 恢复 Association Request 真实 SSID

### 文档核对

- 以 `doc/PWL消息格式V0.3r_副本.pdf` 为协议依据：4.1.5 要求 Association Request 保留关联请求信息并按 3.1 对完整帧体进行保护；5.1.4 的 PWL_OPEN Association Request 在标准关联请求基础上携带 RSNE，没有将标准 SSID 清空的要求。
- 当前 AP 日志明确因 `Station tried to associate with unknown SSID ''` 返回 `status_code=1`；空 SSID 来源是 STA Association 路径额外执行的 `params.ssid_len = 0`，不是 PDF 要求。
- 原 `wxtcode` Association 路径追加 trigger 后直接调用 `wpa_drv_associate()`，没有清空 `params.ssid_len`，因此本轮恢复这一最小行为。

### 做了什么

- 仅删除 Association custom-auth 路径中的 `params.ssid_len = 0`，恢复使用前面已经准备好的真实网络 SSID；Authentication 路径的空 SSID cfg80211 查找保持不变。
- Association 日志改为记录 `ssid_len`，现场应看到 `ssid_len=4`，nl80211 Associate 参数应显示 `SSID=pw2g`。
- 不修改 AP hostapd、mac80211、PN、key、trigger、SM4、MIC 或 replay 逻辑。

### 修改文件

- `package/network/services/hostapd/src/wpa_supplicant/sme.c`
- `doc/log.md`

### 备份

- `../wxtcode_backup/pwl_assoc_real_ssid_20260714_120248/prechange_files.tar.gz`
- `../wxtcode_backup/pwl_assoc_real_ssid_20260714_120248/prechange.diff`
- `prechange_files.tar.gz` SHA256：`541b8a8fb09c76fc2da8a1f3204dec5c575bbdcd314ab881536ac3794109e7ef`

### 编译/验证

- 执行 `make package/network/services/hostapd/compile V=s -j$(nproc)`，返回码 0。
- 编译日志：`/tmp/pwl_assoc_real_ssid_hostapd_20260714.log`。
- 新 STA 包：`bin/packages/aarch64_generic/base/wpa-supplicant_2023-06-22-599d00be-1.2_aarch64_generic.ipk`。
- IPK SHA256：`867375dea01fd297c0258250faddbebe5a99fe0c5146a489de8ba39ddafac882`。
- IPK 内 `/usr/sbin/wpa_supplicant` SHA256：`2d6ace5ffacb78afa5f3ffe4811d690b0c5fec36ff9a626cb6b7a0ce38202947`。
- 未剥离 `wpa_supplicant` SHA256：`466bdc65ce55d728c9bf371fdd7ab7184033c0ad558a8ab408e122cbdec44dcf`。
- `strings` 确认 Association 二进制日志包含 `ssid_len=%u`，同时 Authentication 仍包含 `cfg80211_ssid_len=0`。
- 编译中仍有既有 `sm4_ofb_encrypt` 隐式声明和格式类型等 warning，本轮未引入新 error，未处理无关告警。

### 现场验证点

- 只更新 STA 的 `wpa-supplicant` 包；AP hostapd 和两端当前 `kmod-mac80211` 不变。
- STA 应看到 `Association request ... ssid_len=4` 和 nl80211 `SSID=pw2g`。
- AP 不应再出现 `unknown SSID ''`；Association Response 应为 `status_code=0`，STA 应进入 `CTRL-EVENT-CONNECTED`。
- 关联成功后继续确认 `pw_hs_start()` 和 `0x88B4 MSG1`；如果 nl80211 因 cfg80211 隐藏 BSS 查找失败，则停止放宽 AP 校验，另立“查找 SSID/空口 SSID 分离”任务。

## 2026-07-14 按 PWL V0.3 修正管理帧 PN 生命周期

### 做了什么

- 以 `doc/PWL消息格式V0.3r_副本.pdf` 3.3.2 为协议依据，修正 custom-auth 管理帧 PN：同一发送方向每次增加 2；收到对端首帧后，响应方向从收到 PN 加 1 开始。
- 保留现有严格递增防重放检查，不通过关闭 replay 或认证超时后清 AP 状态绕过问题。
- `SET_MGMT_CONTEXT` 改为按 key 幂等：新 key 才清 peer/TX PN；同 key 重复下发保留 replay 和发送状态，固定旧 PNSTA 不再把 PN 回退；安全模块给出更大 PNSTA 时只允许前进。
- RX 根据对端 PN 计算响应方向候选值后，与接口级和 peer 级当前 TX PN 取较大值，避免延迟到达的旧 AuthResp 把 STA 已推进的发送 PN 从 5 回退到 3。
- 保持当前空口加密、MIC、trigger 和 replay 检查顺序不变，本轮只修 PN 生命周期；`Protected Frame` 位与 PDF 的一致性另立任务，避免与当前认证 replay 修复混改。

### 修改文件

- `package/kernel/mac80211/patches/subsys/991-pwl-custom-auth-mgmt-tx-rx.patch`
- `doc/log.md`

### 备份

- `../wxtcode_backup/pwl_mgmt_pn_lifecycle_20260714_112210/prechange_files.tar.gz`
- `../wxtcode_backup/pwl_mgmt_pn_lifecycle_20260714_112210/prechange.diff`
- `prechange_files.tar.gz` SHA256：`7d25c99b3dff809b0552eb2aced1647f55231f14dd9d801a9329f48b5dc0b554`

### 编译/验证

- 在临时干净 mac80211 源码副本中实际应用 `991-pwl-custom-auth-mgmt-tx-rx.patch`，返回码 0；三个新增文件的 patch hunk 行数分别为 633、106、352，结构检查一致。
- 执行 `make package/kernel/mac80211/clean V=s`，返回码 0。
- 执行 `make package/kernel/mac80211/compile V=s -j$(nproc)`，返回码 0。
- 编译日志：`/tmp/pwl_mgmt_pn_lifecycle_mac80211_20260714.log`。
- 新 IPK：`bin/targets/rockchip/armv8/packages/kmod-mac80211_6.12.38+6.6.15-1_aarch64_generic.ipk`。
- IPK SHA256：`7372115790e38a2be4c1e767199f3f682ee04a4d7429316cc0651656f9715f76`。
- 未剥离 `mac80211.ko` SHA256：`1342b0a00d5258ecbb5f9c61fc0fc6e1caa3d5679e4d74ba5ea1b0387b67023e`。
- `strings` 已确认模块包含新的 `MGMT_CONTEXT ... key=new/reused initial_pn=advanced/preserved` 日志，以及 TX/RX/replay 标记。

### 现场测试要求

- AP 和 STA 都安装同一个新 `kmod-mac80211`，首次测试建议两端都重启一次，确保新模块已加载且从干净 key/PN 状态开始；只重启 AP 只能清 AP 旧 replay 状态，不能证明 STA 已加载本次修复。
- 固定测试 PNSTA=1 时，STA 新构造的 Authentication Request 应看到 PN 低位 `01、03、05`，不再是 `01、02、03`。
- 正常首轮应依次看到：AP 恢复 AuthReq PN=1、AP 发送 AuthResp PN=2、STA 恢复 AuthResp PN=2、STA 发送 AssocReq PN=3、AP 发送 AssocResp PN=4。
- 同 key 认证超时后应看到 `MGMT_CONTEXT key=reused initial_pn=preserved`，后续 STA PN 继续前进，不允许回到 1。

## 2026-07-09 STA 管理帧按 AP 既有格式恢复 GmSSL 软件保护

### 做了什么

- 对比 AP 当前实际编译树确认：AP `custom_mgmt_ap_unprotect_frame()` / `custom_mgmt_ap_protect_frame()` 使用的管理帧格式是 `MAC Header || ClearBody || PC || PN || SM4-OFB(FullBody) || SM4-CBC-MAC`。
- 按现场要求不改 AP/hostapd，不改前置管理链路格式，不把 Auth/Assoc 改成 0x88B4；0x88B4 仍只属于关联后三次握手/PWLOL 数据链路。
- 现场 `AUTH_TIMED_OUT` 的卡点在 STA 发出 Authentication Request 后等待 AP Authentication Response。上一版 STA 只追加 trigger trailer 走标准 `wpa_drv_authenticate()`，和 AP 现有完整受保护管理帧解密入口不匹配，因此 AP 不会回保护后的 Auth Response。
- 新增 STA 侧 GmSSL 软件管理帧保护/解保护实现：
  - `custom_mgmt_sta_protect_frame()` 输出格式与 AP 完全一致：`MAC Header || ClearBody || PC || PN || SM4-OFB(FullBody) || SM4-CBC-MAC`。
  - `custom_mgmt_sta_unprotect_frame()` 用同格式解密 AP Authentication/Association Response，并校验 ClearBody、MIC 和 PN 重放。
  - 使用 GmSSL 软件 SM4-OFB 和 SM4-CBC-MAC；管理帧阶段不下发内核/硬件 key，data key install 仍留在三次握手完成后的数据帧阶段。
- `sme.c` 中 Auth 保护路径改为先构造完整 Authentication Request，调用 `custom_mgmt_sta_protect_frame()`，再截取 Auth 固定字段后的 `PC || PN || SM4-OFB(FullBody) || SM4-CBC-MAC` 作为标准 `wpa_drv_authenticate()` 的 IE payload 发送。这样 AP 看到的管理帧格式不变，同时 STA 仍走内核 nl80211 认证状态机。
- `sme.c` 中 Assoc 保护路径仍构造完整 Association/Reassociation Request，调用 `custom_mgmt_sta_protect_frame()` 后通过 `wpa_drv_send_mlme()` 发送。当前 AP 格式要求 PC 紧跟关联固定字段，标准 nl80211 关联命令会插入 SSID/速率 IE，不能直接复用为完整保护格式。
- `events.c` 中补 AP 返回保护帧解密：
  - Auth Response 在 `EVENT_RX_MGMT` 中解密后转交 `sme_event_auth()`。
  - Assoc Response 在 `EVENT_ASSOC` 中解密后替换 `resp_frame` / `resp_ies` 供原状态机继续处理。
- 新增关键日志：
  - `PWL_STA_TX_AP_AUTH`
  - `PWL_STA_RX_AP_AUTH`
  - `PWL_STA_TX_AP_ASSOC`
  - `PWL_STA_RX_AP_ASSOC`
  - `nl80211_auth=1`
  - `[CUSTOM_AUTH_STA] Protected TX frame ... format=mac_clear_pc_pn_cipher_mic crypto=gmssl_sw`
  - `[CUSTOM_AUTH_STA] Unprotected RX frame ... format=mac_clear_pc_pn_cipher_mic crypto=gmssl_sw`

### 修改文件

- `package/network/services/hostapd/src/wpa_supplicant/custom_auth_sta.c`
- `package/network/services/hostapd/src/wpa_supplicant/custom_auth_sta.h`
- `package/network/services/hostapd/src/wpa_supplicant/sme.c`
- `package/network/services/hostapd/src/wpa_supplicant/events.c`
- `package/network/services/hostapd/src/wpa_supplicant/wpa_supplicant_i.h`
- `package/network/services/hostapd/src/wpa_supplicant/Makefile`
- `doc/log.md`

### 备份

- `../wxtcode_backup/pwl_sta_mgmt_sw_protect_no_format_change_20260709_182455/prechange_files.tar.gz`
- `../wxtcode_backup/pwl_sta_mgmt_sw_protect_no_format_change_20260709_182455/prechange.diff`

### 编译/验证

- `make package/network/services/hostapd/compile V=s -j$(nproc)` 返回 0。
- 重新生成 STA 包：
  - `bin/packages/aarch64_generic/base/wpa-supplicant_2023-06-22-599d00be-1.2_aarch64_generic.ipk`
  - 时间 `2026-07-09 18:47:31 +0800`，大小 `493674`。
- 新 STA IPK SHA256：
  - `0dd9846b8f7a116a1691e900880df08a873d739c28701cda46356baff3739420`
- `strings` 确认新 `wpa_supplicant` 包含：
  - `PWL_STA_TX_AP_AUTH`
  - `PWL_STA_RX_AP_AUTH`
  - `PWL_STA_TX_AP_ASSOC`
  - `PWL_STA_RX_AP_ASSOC`
  - `nl80211_auth=1`
  - `Authentication request uses standard nl80211 auth with protected trailer`
  - `[CUSTOM_AUTH_STA] Protected TX frame`
  - `[CUSTOM_AUTH_STA] Unprotected RX frame`
  - `format=mac_clear_pc_pn_cipher_mic`
  - `mgmt_crypto=gmssl_sw`
- 本次构建系统也顺带重新生成了 `hostapd_2023-06-22-599d00be-1.2_aarch64_generic.ipk`，时间 `2026-07-09 18:47:01 +0800`，但 `strings` 只看到 `CUSTOM_AUTH: AP key (fixed)`，没有 `Trying to unprotect` / `Protecting Authentication Response` / `Protected frame clear_body` 等 AP 管理帧保护日志。按“hostapd 先不要动”，这次不要安装该 hostapd 包，只更新 STA 的 `wpa-supplicant` 包。

### 现场验证点

- STA 应先看到 `PWL_STA_TX_AP_AUTH` 和 `[CUSTOM_AUTH_STA] Protected TX frame`。
- AP 侧如果收到并进入既有管理帧解密，应看到 `[CUSTOM_AUTH] Trying to unprotect frame type=176`。
- STA 收到 AP 保护 Auth Response 后应看到 `PWL_STA_RX_AP_AUTH: decrypted response accepted`，随后进入 `PWL_STA_TX_AP_ASSOC`。
- 如果 AP 没有 `Trying to unprotect`，说明保护 Auth 帧没有到 AP/驱动入口；如果 AP 报 MIC mismatch，说明 key/PN/格式仍不一致；如果 STA 报 `failed to decrypt protected response`，说明 AP 返回明文或 AP 使用了不同 key/PN。

## 2026-07-09 认证/关联阶段保持 GmSSL 软件路径并补 AP RX 日志

### 做了什么

- 按现场日志确认 STA 卡在认证前：`[CUSTOM_AUTH] Failed to install PWL key+PN: -95`，还没有真正发出 Authentication Request，随后状态机回到扫描/选网。
- 修正 STA 认证前处理边界：认证/关联管理阶段不再把 `wpa_drv_vendor_cmd(...CUSTOM_AUTH_VENDOR_SUBCMD_SET_KEY...)` 作为必需步骤，也不再因为 `-95` 中断连接流程。
- `sme.c` 中将认证前 key/PN 处理改为 `sme_custom_auth_prepare_pwl_sw_key()`：
  - 只校验 `PreUnicastKey` 和 PN 长度。
  - 日志明确标注 `mgmt_crypto=gmssl_sw` / `skip_vendor_key_install=1` / `data_key_install=later`。
  - 管理帧/PWLOL 阶段继续使用现有 `pwl_sm4_ofb()`、`pwl_sm4_cbcmac()` GmSSL 软件实现；数据帧传输阶段再进入独立 data key install 和硬件加密验证。
- 新增 STA 侧 AP 返回帧日志：
  - `PWL_STA_RX_AP_AUTH`：打印 `EVENT_AUTH` 中 AP Authentication Response 的 peer/bssid/auth_type/transaction/status/IE 长度，并打印 response IEs。
  - `PWL_STA_RX_AP_ASSOC`：打印 `EVENT_ASSOC` / `EVENT_ASSOCINFO` / `EVENT_ASSOC_REJECT` 的 BSSID、状态、req/resp IE 长度、response frame 长度，并打印相关 IE/frame。
  - `PWL_STA_RX_AP_MGMT`：如果驱动上报原始 `EVENT_RX_MGMT`，打印 AP 发来的 Authentication / Association Response 原始管理帧摘要和 hexdump。
  - `PWL_STA_RX_AP_MSG`：打印 PWLOL `0x88B4` L2 收到 AP MSG 的入口日志。

### 修改文件

- `package/network/services/hostapd/src/wpa_supplicant/sme.c`
- `package/network/services/hostapd/src/wpa_supplicant/events.c`
- `package/network/services/hostapd/src/wpa_supplicant/pw_three_way_handshake.c`
- `doc/log.md`

### 备份

- `../wxtcode_backup/pwl_sta_rx_ap_frame_logs_20260709_180731/prechange_files.tar.gz`
- `../wxtcode_backup/pwl_mgmt_gmssl_sw_rx_logs_20260709_181103/prechange_files.tar.gz`

### 编译/验证

- `make package/network/services/hostapd/compile V=s -j$(nproc)` 返回 0。
- 编译日志：
  - `/tmp/pwl_mgmt_gmssl_sw_rx_logs_compile.log`
  - `/tmp/pwl_mgmt_gmssl_sw_rx_logs_compile_final.log`
- 重新生成：
  - `bin/packages/aarch64_generic/base/wpa-supplicant_2023-06-22-599d00be-1.2_aarch64_generic.ipk`
  - `build_dir/target-aarch64_generic_musl/hostapd-supplicant-full-internal/hostapd-2023-06-22-599d00be/wpa_supplicant/wpa_supplicant`
- 新 IPK SHA256：
  - `457baa0a0273958ff252c7f6a9cca7b436fd7fb85156d97c1e0784bba9b4a01c`
- `strings` 确认新二进制包含：
  - `[CUSTOM_AUTH] PWL mgmt key prepared for GmSSL software path`
  - `skip_vendor_key_install=1`
  - `PWL_STA_RX_AP_AUTH`
  - `PWL_STA_RX_AP_ASSOC`
  - `PWL_STA_RX_AP_MGMT`
  - `PWL_STA_RX_AP_MSG`
- `strings` 确认新二进制不再包含旧的阻断日志：
  - `[CUSTOM_AUTH] Failed to install PWL key+PN`
- 编译日志仍有既有 warning：
  - `pwl_sm4_ofb_cmac.c: implicit declaration of function 'sm4_ofb_encrypt'`
  - AP `pwl_key_lib.c` 的格式化 warning。
  这些 warning 非本轮新增阻断项，最终链接和打包通过。

## 2026-07-09 STA 扫描恢复 PWL_SSID，认证/关联保持 6 月 3 日版本

### 做了什么

- 按现场要求继续只处理 STA/wpa_supplicant，未修改 AP/hostapd 源码。
- 从远程 `origin/main` 拉取并检查：远程只有一个 `wpa相关源码` 快照，且其中 `wpa_supplicant/sme.c` 是接近原始 hostap 的普通认证/关联版本，不包含当前需要的 `[CUSTOM_AUTH] Auth path/Assoc path`，不能作为本次认证/关联恢复参考。
- 确认当前 `wpa_supplicant/sme.c` 与 `../wxtcode_backup/pwl_hs_20260603_ukey_core_calls/prechange_files.tar.gz` 中的 6 月 3 日版本完全一致：
  - SHA256 均为 `8ec9518ec0855ab28cb400ce244a4ad41faa96836f8a097e5f63057e41262b68`。
  - `diff` 为空。
  - 认证路径保留 `SME: Trying to authenticate...`、`PWL_GetSTAAuthReq()`、认证前 key+PN vendor cmd 安装、Auth trigger 追加和标准 `wpa_drv_authenticate()`。
  - 关联路径保留 `Trying to associate...`、Assoc trigger 追加和标准 `wpa_drv_associate()`。
- 确认当前 `wpa_supplicant/events.c` 仍保留关联成功后进入 PWL 三次握手的完成态逻辑：
  - `PW_HS gate: assoc success forces PWL handshake`
  - `PW_HS: assoc success hit forced handshake gate`
  - `PW_HS: handshake MSG1 sent, keep association state until MSG2/MSG3`
- 新增并固化 `package/network/services/hostapd/src/wpa_supplicant/bss.c` overlay，避免重新解包后丢失 STA 扫描侧 PWL 解析。
- 在 `bss.c` 中补回 PWL AP 扫描识别和解密恢复：
  - 只识别 PWL vendor IE `00:ee:ff:fe`。
  - 解析 `PWL_SSID(0x26)`、`PWL_SecPara(0x20)`、`PWL_AEAD(0x21)`。
  - 调用现有 `PWL_ParseAPSecPara()` 固定测试接口拿扫描阶段 key。
  - 使用现有 GmSSL 软件 SM4-OFB/CBC-MAC 解密并校验 PWL_AEAD。
  - 从解密明文里恢复标准 SSID IE 和 RSNE，把非空 SSID 写入 BSS 表。
  - 缓存 `cipher/akm/BPN` 到 `global_set_pwl_sta_auth_ctx()`，供后续 `sme.c` 认证前 `PWL_GetSTAAuthReq()` 使用。
- 简化非目标 Beacon/vendor IE 日志：不再对其它 AP 或非目标 vendor IE 打 INFO；只有目标 PWL AP 成功或解析失败时打印 `PWL_SCAN` 日志。

### 修改文件

- `package/network/services/hostapd/src/wpa_supplicant/bss.c`
- `doc/log.md`

### 备份

- `codex_backups/pwl_wpa_restore_pwl_scan_auth_assoc_20260709_174232/prechange_sta_overlay.tar.gz`
- `codex_backups/pwl_wpa_restore_pwl_scan_auth_assoc_20260709_174232/prechange.diff`

### 编译/验证

- `make package/network/services/hostapd/clean package/network/services/hostapd/compile V=s -j$(nproc)` 返回 0。
- 编译日志：`/tmp/pwl_wpa_restore_pwl_scan_auth_assoc_compile.log`
- 重新生成：
  - `bin/packages/aarch64_generic/base/wpa-supplicant_2023-06-22-599d00be-1.2_aarch64_generic.ipk`
  - `build_dir/target-aarch64_generic_musl/hostapd-supplicant-full-internal/hostapd-2023-06-22-599d00be/wpa_supplicant/wpa_supplicant`
- `sha256sum` 确认 overlay `bss.c` 已进入 build_dir：
  - `7f031cf831923b3c66db93693eb7c9b4ec0c6ff53d15f2043dcceacec016c217`
- `strings` 确认新 `wpa_supplicant` 包含：
  - `PWL_SCAN: found custom OUI AP`
  - `PWL_SCAN: recovered standard SSID`
  - `CTRL-EVENT-SCAN-RESULTS`
  - `SME: Trying to authenticate with`
  - `[CUSTOM_AUTH] Auth path`
  - `Trying to associate with`
  - `[CUSTOM_AUTH] Assoc path`
  - `PW_HS gate: assoc success forces PWL handshake`
  - `PWL_GetSTAAuthReq`
  - `PWL_GetSTAAuthConf`
  - `PW_HS: PWL three-way handshake completed successfully`
- `readelf -d` 确认新 `wpa_supplicant` 依赖包含 `libpwlwkf.so` 和 `libgmssl.so.3`。
- 编译日志仍有既有 warning：
  - `pwl_sm4_ofb_cmac.c: implicit declaration of function 'sm4_ofb_encrypt'`
  - AP `pwl_key_lib.c` 的格式化 warning。
  这些 warning 非本轮新增阻断项，最终链接和打包通过。

## 2026-07-09 STA/wpa_supplicant 修正到 6 月 3 日接口补全版

### 做了什么

- 纠正上一轮把 STA 侧回到 2026-06-12 备份的偏差：6 月 3 日“接口补全”版本还包含 SME 认证/关联入口，上一轮漏掉 `wpa_supplicant/sme.c` 后会导致 STA 侧前置日志明显减少。
- 只恢复 STA/wpa_supplicant overlay，未修改 AP/hostapd 代码。
- 从 `../wxtcode_backup/pwl_hs_20260603_ukey_core_calls/prechange_files.tar.gz` 恢复 `wpa_supplicant/sme.c`：
  - 恢复 `SME: Trying to authenticate...`、`Trying to associate...` 等扫描后的认证/关联链路日志。
  - 恢复 `[CUSTOM_AUTH]` PWL_AEAD 检测、Auth/Assoc trigger 追加。
  - 恢复 `PWL_GetSTAAuthReq()` 调用结果缓存，以及认证前通过 vendor command 安装 PWL key+PN 的入口。
- 未把当前 `pw_three_way_handshake.c` 降级到 6 月 3 日 pre 文件；当前版本已经包含更完整的 `PWL_GetSTAAuthConf()` 入参组装、MSG2 AuthRes/BNotify 解析和 MSG3 AuthConf/BRes 生成逻辑。

### 备份

- `codex_backups/pwl_wpa_restore_20260603_interface_complete_20260709_171242/pre_restore_wpa_overlay.tar.gz`

### 编译/验证

- `make package/network/services/hostapd/clean package/network/services/hostapd/compile V=s -j$(nproc)` 返回 0。
- 编译日志：`/tmp/pwl_wpa_restore_20260603_interface_complete_compile.log`
- 重新生成 STA 包：
  - `bin/packages/aarch64_generic/base/wpa-supplicant_2023-06-22-599d00be-1.2_aarch64_generic.ipk`
  - `build_dir/target-aarch64_generic_musl/hostapd-supplicant-full-internal/hostapd-2023-06-22-599d00be/wpa_supplicant/wpa_supplicant`
- `sha256sum` 确认 overlay 与 build_dir 中的 `wpa_supplicant/sme.c` 都是 6 月 3 日接口补全版：
  - `8ec9518ec0855ab28cb400ce244a4ad41faa96836f8a097e5f63057e41262b68`
- `strings` 确认新 `wpa_supplicant` 包含：
  - `CTRL-EVENT-SCAN-RESULTS`
  - `SME: Trying to authenticate with`
  - `[CUSTOM_AUTH] Auth path`
  - `[CUSTOM_AUTH] Installed PWL key+PN through vendor command`
  - `Trying to associate with`
  - `[CUSTOM_AUTH] Assoc path`
  - `PW_HS gate: assoc success forces PWL handshake`
  - `PWL_GetSTAAuthReq`
  - `PWL_GetSTAAuthConf`
  - `PW_HS: PWL three-way handshake completed successfully`
- `readelf -d` 确认新 `wpa_supplicant` 动态依赖包含 `libpwlwkf.so` 和 `libgmssl.so.3`。
- 编译日志仍有 `sm4_ofb_encrypt` 头文件声明 warning；最终二进制已链接 `libgmssl.so.3`，`strings` 可见 `sm4_set_encrypt_key`、`sm4_ofb_encrypt`、`sm4_cbc_mac_*` 符号。

### 现场定位备注

- 当前 STA 侧扫描/认证/关联/三次握手日志已经在二进制中。
- 如果板端按 SSID 仍扫不到或匹配不到 AP，需要优先看 AP beacon/probe response：当前 AP `beacon.c` 标准 SSID IE 被写成长度 0，真实 SSID 放在自定义 PWL IE 中；本轮按要求未修改 hostapd。

## 2026-07-09 STA/wpa_supplicant 回滚到 6 月三次握手完成态

### 做了什么

- 按现场要求只回滚 STA/wpa_supplicant 侧，未修改 AP `hostapd.c` 和 AP Makefile。
- 从 `codex_backups/hostapd_wpa_supplicant_20260612_194352/hostapd_wpa_supplicant_code_backup.tar.gz` 恢复 2026-06-12 的 STA overlay：
  - `wpa_supplicant/events.c`
  - `wpa_supplicant/wpa_supplicant_i.h`
  - `wpa_supplicant/Makefile`
  - `pw_three_way_handshake.*`
  - `pw_hs_common.h`
  - `global_sta_key.*`
  - `pwl_sta_key.*`
  - `pwl_sm4_ofb_cmac.*`
  - `pwlwkf.h`
- 恢复 6 月时的扫描/关联入口日志，包括 `PW_HS gate: scan PWL TLV`、`PW_HS gate: assoc success forces PWL handshake`、`PW_HS: assoc success hit forced handshake gate`。
- 恢复三次握手完成态：MSG3 发送成功后进入 `PW_HS: PWL three-way handshake completed successfully`，随后调用 `wpa_supplicant_set_state(WPA_COMPLETED)` 并打印 `PW_HS_NET`。
- 移除当前 STA 侧 data key install 入口和 data crypto overlay，删除 `991-pwl-data-rkcrypto-objects.patch`、`994-pwl-sta-three-way-data-key-hooks.patch`，保留 `992-pwl-data-set-key.patch` 以避免影响当前 AP/driver 公共枚举依赖。
- 仅为适配当前 staging 头文件路径，将 STA 本地 `pwl_sm4_ofb_cmac.c` 的 GmSSL include 从裸 `sm4.h`/`sm4_cbc_mac.h` 改为 `<gmssl/sm4.h>`/`<gmssl/sm4_cbc_mac.h>`；未改变握手状态机逻辑。

### 备份

- `codex_backups/pwl_wpa_rollback_to_20260603_hs_complete_20260709_164500/pre_rollback_wpa_files.tar.gz`
- `codex_backups/pwl_wpa_rollback_to_20260603_hs_complete_20260709_164500/pre_rollback.diff`

### 编译/验证

- `make package/network/services/hostapd/compile V=s -j$(nproc)` 返回 0。
- 编译日志：`/tmp/pwl_wpa_rollback_to_20260612_compile.log`
- 重新生成：
  - `bin/packages/aarch64_generic/base/wpa-supplicant_2023-06-22-599d00be-1.2_aarch64_generic.ipk`
  - `build_dir/target-aarch64_generic_musl/hostapd-supplicant-full-internal/hostapd-2023-06-22-599d00be/wpa_supplicant/wpa_supplicant`
- `strings` 确认新 `wpa_supplicant` 包含：
  - `PW_HS gate: scan PWL TLV`
  - `PW_HS gate: assoc success forces PWL handshake`
  - `PW_HS: handshake MSG1 sent, keep association state until MSG2/MSG3`
  - `PW_HS: PWL three-way handshake completed successfully`
  - `PW_HS_NET[%s]: after WPA_COMPLETED ...`
- `strings` 未发现 `PWL_DATA_KEY_INSTALL_STA`/`PWL_DATA` data-key install 日志。

## 2026-06-25 数据帧 mac80211 开发计划补充备份和日志限制

### 做了什么

- 在 `doc/pwl_data_frame_mac80211_crypto_plan.md` 中补充开发限制：后续每轮代码修改前必须先列出待改文件并备份，修改后必须更新 `doc/log.md`。
- 明确备份目录、`prechange_files.tar.gz`、`prechange.diff`、编译日志路径、返回码记录和敏感材料不落日志的要求。
- 明确 mac80211/cfg80211 内核阶段和 hostapd/wpa_supplicant set-key 阶段需要优先备份的文件分组。

### 修改文件

- `doc/pwl_data_frame_mac80211_crypto_plan.md`
- `doc/log.md`

### 备份

- `codex_backups/pwl_data_mac80211_plan_restrictions_20260625/prechange_files.tar.gz`

### 编译/验证

- 本轮只修改开发计划和日志，未触发代码编译。

### 下一步

- 进入正式开发前，按计划先备份本轮实际要改的 mac80211/cfg80211 或 hostapd/wpa_supplicant 文件，再开始代码修改。

## 2026-06-24 数据帧 `librkcrypto` 用户态后端接入

### 做了什么

- 新增并固化 `package/network/services/hostapd/src/src/common/pwl_data_crypto.*` 和 `pwl_sm4_ofb_cmac.*`，作为 AP/STA 共用的数据帧 crypto 后端。
- 在 `CONFIG_PWL_DATA_RKCRYPTO` 下，数据帧 SM4-OFB 加解密调用 `rk_crypto_init()`、`rk_cipher_init()`、`rk_cipher_crypt_virt()`、`rk_cipher_final()`，运行时依赖 `librkcrypto.so.1`。
- MIC 仍保持现有 SM4-CBC-MAC 软件兼容实现，不改空口 MIC 类型和帧格式。
- 新增数据面 `next_tx_pn()` 和 `check_rx_pn()`，用于后续 TX/RX 封装入口统一推进 TX PN、检查并更新 RX RSC。
- 补充 `package/network/services/hostapd/patches/991-pwl-data-rkcrypto-objects.patch`，使 hostapd 和 wpa_supplicant 在 `CONFIG_CUSTOM_AUTH=y` 时编入公共数据面对象。
- 本轮没有修改 Beacon、Authentication、Association、MSG1/MSG2/MSG3 的构造、解析、软件 SM4-OFB 或 CBC-MAC 路径。

### 修改文件

- `package/network/services/hostapd/src/src/common/pwl_data_crypto.c`
- `package/network/services/hostapd/src/src/common/pwl_data_crypto.h`
- `package/network/services/hostapd/src/src/common/pwl_sm4_ofb_cmac.c`
- `package/network/services/hostapd/src/src/common/pwl_sm4_ofb_cmac.h`
- `package/network/services/hostapd/src/src/ap/pwl_data_crypto.h`
- `package/network/services/hostapd/src/src/ap/pwl_sm4_ofb_cmac.h`
- `package/network/services/hostapd/src/wpa_supplicant/pwl_data_crypto.h`
- `package/network/services/hostapd/src/wpa_supplicant/pwl_sm4_ofb_cmac.h`
- `package/network/services/hostapd/patches/991-pwl-data-rkcrypto-objects.patch`
- `build_dir/target-aarch64_generic_musl/hostapd-full-internal/hostapd-2023-06-22-599d00be/src/common/pwl_data_crypto.c`
- `build_dir/target-aarch64_generic_musl/hostapd-full-internal/hostapd-2023-06-22-599d00be/src/common/pwl_data_crypto.h`
- `build_dir/target-aarch64_generic_musl/hostapd-supplicant-full-internal/hostapd-2023-06-22-599d00be/wpa_supplicant/pwl_data_crypto.c`
- `build_dir/target-aarch64_generic_musl/hostapd-supplicant-full-internal/hostapd-2023-06-22-599d00be/wpa_supplicant/pwl_data_crypto.h`

### 编译/验证

- 直接增量编译 AP `hostapd` 通过，重新生成：
  - `build_dir/target-aarch64_generic_musl/hostapd-full-internal/hostapd-2023-06-22-599d00be/hostapd/hostapd`
- 直接增量编译 STA `wpa_supplicant` 通过，重新生成：
  - `build_dir/target-aarch64_generic_musl/hostapd-supplicant-full-internal/hostapd-2023-06-22-599d00be/wpa_supplicant/wpa_supplicant`
- `readelf -d` 确认 AP/STA 二进制均包含 `NEEDED librkcrypto.so.1`。
- `nm` 确认 AP/STA 二进制均导出数据面接口：
  - `pwl_data_crypto_install_peer`
  - `pwl_data_crypto_next_tx_pn`
  - `pwl_data_crypto_check_rx_pn`
  - `pwl_data_crypto_encrypt_payload`
  - `pwl_data_crypto_decrypt_payload`
  - `pwl_data_crypto_calc_mic`
  - `pwl_data_crypto_verify_mic`
- `nm -u` 确认数据面对象引用 `rk_crypto_init`、`rk_cipher_init`、`rk_cipher_crypt_virt`、`rk_cipher_final`。
- 已整理板端用户态测试包：
  - `pwl_rkcrypto_userland_aarch64_generic_20260624.tar.gz`
  - SHA256：`ea09d4415d6f7e264391d18b5e691f5354eb0751f682a911be7766bd20e69994`

### 当前缺口

- 当前源码搜索确认：`encrypt_payload()`、`decrypt_payload()`、`calc_mic()`、`verify_mic()` 仍未被正式业务数据帧 TX/RX 路径调用。
- STA 侧当前只在 MSG3 发送成功后安装/清理 data context；AP 当前 `aarch64_generic` build_dir 中没有发现 `pwl_data_crypto_install_peer()` 调用点。
- hostapd/wpa_supplicant 普通形态不承载所有 IP/ARP/DHCP 业务帧；若不新增用户态 PWL 数据隧道、raw/bridge RX/TX hook、TUN/TAP/ebpf/netfilter 接入或驱动/mac80211 hook，普通业务数据不会自动经过 `pwl_data_crypto_*()`。

### 下一步

- 恢复或固化 AP 侧 PWL 三次握手状态机后，在 MSG3 校验通过处安装 AP data context。
- 明确正式业务数据帧承载入口：用户态隧道或 bridge/raw hook 只能二选一落地；入口确定后才能把 TX 串成 `next_tx_pn -> encrypt_payload -> calc_mic -> send`，RX 串成 `check_rx_pn -> verify_mic -> decrypt_payload -> deliver`。
- 板端验证时先确认二进制依赖、`rk_crypto_init()` 和 data context 安装日志；不能仅凭 `librkcrypto.so.1` 依赖判断普通业务数据已经被硬件加密。

## 2026-06-23 数据帧 data crypto 第一阶段实现

### 做了什么

- AP 和 STA 同步新增 `pwl_data_crypto` 模块，建立正式业务数据帧专用的 host-side data crypto context：peer、role、key id、cipher、TX PN、RX RSC、MIC、replay/drop 计数和生命周期清理。
- AP 侧从 `PWL_GetAPAuthRes()` 解析结果新增缓存数据帧单播 key、组播/广播 key、GPN、SSID key 的长度和状态；MSG3 验证通过并进入 `COMPLETED` 后激活 STA 对应 data context。
- STA 侧从 `PWL_GetSTAAuthConf()` 解析结果新增缓存数据帧单播 key、组播/广播 key、GPN、SSID key；MSG3 发送成功后安装 data context，握手失败、重启握手时清理旧 context。
- 新增 data crypto 后端默认使用现有软件 SM4-OFB/CBC-MAC 兼容实现；预留 `CONFIG_PWL_DATA_RKCRYPTO` 分支，目标板 `librkcrypto` 头文件和库进入 staging 后切到 `rk_crypto_init()` + `rk_cipher_init()` + `rk_cipher_crypt_virt()`。
- 明确没有新增 `wpa_drv_set_key()`、`hostapd_drv_set_key()` 或 vendor set-key；Beacon、认证、关联和 MSG1/MSG2/MSG3 的现有软件加解密/MIC 调用未改成新模块。

### 修改文件

- `build_dir/target-aarch64_generic_musl/hostapd-full-internal/hostapd-2023-06-22-599d00be/hostapd/Makefile`
- `build_dir/target-aarch64_generic_musl/hostapd-full-internal/hostapd-2023-06-22-599d00be/src/ap/hostapd.c`
- `build_dir/target-aarch64_generic_musl/hostapd-full-internal/hostapd-2023-06-22-599d00be/src/ap/pwl_data_crypto.c`
- `build_dir/target-aarch64_generic_musl/hostapd-full-internal/hostapd-2023-06-22-599d00be/src/ap/pwl_data_crypto.h`
- `build_dir/target-aarch64_generic_musl/hostapd-supplicant-full-internal/hostapd-2023-06-22-599d00be/wpa_supplicant/Makefile`
- `build_dir/target-aarch64_generic_musl/hostapd-supplicant-full-internal/hostapd-2023-06-22-599d00be/wpa_supplicant/pw_three_way_handshake.c`
- `build_dir/target-aarch64_generic_musl/hostapd-supplicant-full-internal/hostapd-2023-06-22-599d00be/wpa_supplicant/pwl_data_crypto.c`
- `build_dir/target-aarch64_generic_musl/hostapd-supplicant-full-internal/hostapd-2023-06-22-599d00be/wpa_supplicant/pwl_data_crypto.h`
- `doc/log.md`

### 备份目录

- `../wxtcode_backup/pwl_hs_20260623_data_crypto_stage1_impl/prechange_files.tar.gz`

### 编译/测试

- 源码搜索确认新增数据帧逻辑没有新增驱动/固件 set-key 调用；搜到的 `hostapd_drv_set_key()` 是 hostapd 既有代码。
- 源码搜索确认 MSG1/MSG2/MSG3 现有 `pwl_sm4_ofb()`、`pwl_sm4_cbcmac()` 管理/握手帧软件加密路径仍保留在原调用点。
- `make package/network/services/hostapd/compile V=s -j$(nproc)` 首次在沙箱内失败于 `fakeroot daemon: socket (Operation not permitted)`；提权重跑通过。
- 提权编译日志 `/tmp/pwl_hs_data_crypto_stage1_compile_escalated.log` 显示 AP `hostapd` 和 STA `wpa_supplicant` 均编入 `pwl_data_crypto.o`，并生成 `hostapd_2023-06-22-599d00be-1.2_aarch64_generic.ipk`、`wpa-supplicant_2023-06-22-599d00be-1.2_aarch64_generic.ipk`。

### 下一步

- 将当前 build_dir 第一阶段实现固化为 `package/network/services/hostapd` 补丁，避免源码重新解包后丢失。
- 等 `librkcrypto` 用户态库正式进入 OpenWrt staging/rootfs 后，启用 `CONFIG_PWL_DATA_RKCRYPTO` 并链接 `-lrkcrypto`。
- 继续接入正式业务数据帧 TX/RX 封装入口，让三次握手完成后的数据帧实际调用 `pwl_data_crypto_encrypt_payload()`、`pwl_data_crypto_decrypt_payload()`、`pwl_data_crypto_calc_mic()` 和 `pwl_data_crypto_verify_mic()`，再做板端 AP/STA 联调。

## 2026-06-23 数据帧加密后端详细开发计划

### 做了什么

- 在阶段 5 补充正式业务数据帧加密方式改造的详细开发计划，覆盖代码边界、`librkcrypto` 打包链接、数据面 `pwl_crypto_ops`、`pwl_data_crypto_ctx`、SM4-OFB 后端、CBC-MAC/MIC、TX/RX 数据路径和生命周期清理。
- 明确 `librkcrypto_test -throughput` 的参考调用链：`test/main.c` 解析 `-throughput` 后调用 `test_throughput()`，`test/test_throughput.c` 的 cipher 路径使用 `rk_cipher_init()` + `rk_cipher_crypt_virt()`，首版数据帧加解密按该接口接入。
- 明确正式业务数据帧加密失败时 fail closed，不允许明文放行；CBC-MAC 硬件路径只有在 `RK_ALGO_CBCMAC_SM4` 板端验证通过后才能启用，否则保持现有软件 CBC-MAC 兼容实现。
- 增加完整测试计划：静态边界、编译链接、板端能力、功能联调、异常安全和性能测试。

### 修改文件

- `doc/docs/wapi_three_way_handshake_design.md`
- `doc/log.md`

### 备份目录

- `../wxtcode_backup/pwl_hs_20260623_data_crypto_impl_plan/prechange_files.tar.gz`

### 编译/测试

- 本轮只修改开发文档，未修改代码，未执行编译。
- 文档内容基于 `doc/crypto/rkcrypto-1.0.0/test/test_throughput.c` 和 `doc/crypto/rkcrypto-1.0.0/include/rkcrypto_core.h` 的接口阅读结果补充。

### 下一步

- 进入代码实现前，继续按要求备份将修改的 hostapd/wpa_supplicant/PWL 数据面文件；首轮代码只新增数据帧 `librkcrypto` 后端和数据面 context，不触碰 Beacon、认证、关联和三次握手握手帧软件加密路径。

## 2026-06-23 数据帧密钥管理方案收敛

### 做了什么

- 将阶段 5 从“正式数据 key 安装”改为“正式数据帧密钥管理和 `librkcrypto` 后端”。
- 明确数据帧 key、key id、cipher、TX PN、RX RSC、防重放窗口和生命周期只能来自 UKey/PWL 三次握手输出或确认结果。
- 明确 STA/AP 只建立 RK3568 主控侧 PWL 数据面 key 上下文，不调用 `wpa_drv_set_key()`、`hostapd_drv_set_key()`，不新增数据面 vendor command 给 Wi-Fi 驱动下发 WAPI/SMS4 数据 key。
- 补充 per-STA 数据面上下文、组播/广播 key 轮换状态、失败清理、重关联重建上下文和日志脱敏要求。
- 同步修正 5.6“正式数据传输密钥交互”旧描述：完成后只激活主控侧数据面 key 上下文，不再建议通过 `wpa_drv_set_key()` / `hostapd_drv_set_key()` 或新增数据面 vendor command 给 Wi-Fi 驱动安装数据 key。

### 修改文件

- `doc/docs/wapi_three_way_handshake_design.md`
- `doc/log.md`

### 备份目录

- `../wxtcode_backup/pwl_hs_20260623_data_key_mgmt_plan/prechange_files.tar.gz`

### 编译/测试

- 本轮只修改开发文档，未修改代码，未执行编译。

### 下一步

- 后续代码实现时新增或整理主控侧 PWL 数据面上下文结构，并把 `librkcrypto` 只接入该数据面后端，不触碰 Beacon、认证、关联和三次握手握手帧的软件加密代码。

## 2026-06-23 管理帧软件加密边界补充

### 做了什么

- 按最新要求补充开发边界：Beacon/Probe Response、Authentication、Association 以及三次握手相关管理帧/握手帧继续走现有软件加密路径。
- 明确数据帧 `librkcrypto` 接入只覆盖三次握手完成后的正式业务数据帧，不得修改上述管理帧和握手帧的现有构造、解析、软件加密/MIC 和 key 安装代码。

### 修改文件

- `doc/docs/wapi_three_way_handshake_design.md`
- `doc/log.md`

### 备份目录

- `../wxtcode_backup/pwl_hs_20260623_mgmt_sw_crypto_boundary/prechange_files.tar.gz`

### 编译/测试

- 本轮只修改开发文档，未修改代码，未执行编译。

### 下一步

- 后续实现数据帧 `librkcrypto` 后端时，只在数据面 `pwl_crypto_ops` 后端及其依赖打包/链接范围内改动，避开 Beacon、认证、关联和三次握手握手帧现有软件加密代码。

## 2026-06-23 数据帧 librkcrypto 开发方案补充

### 做了什么

- 按最新需求补充数据帧开发方案：三次握手以前的管理帧继续走现有 custom-auth 管理帧保护链路，加密方式不变。
- 将三次握手完成后的正式业务数据帧后端明确为 RK3568 主控侧 `librkcrypto`，加密类型、帧格式、key id、PN/RSC 和 MIC 类型保持现有 PWL 数据面定义不变。
- 明确首版优先使用 `rk_cipher_crypt_virt()` 接入 SM4-OFB，正确性稳定后再评估 `rk_crypto_mem_alloc()` + `rk_cipher_crypt()` 的 dma-fd 路径。
- 明确 `RK_ALGO_CBCMAC_SM4` 需要板端验证；不可用时只作为能力缺口记录，并保持现有 CBC-MAC 兼容实现，不能改变空口帧格式或 MIC 类型。

### 修改文件

- `doc/docs/wapi_three_way_handshake_design.md`
- `doc/log.md`

### 备份目录

- `../wxtcode_backup/pwl_hs_20260623_librkcrypto_data_plan/prechange_files.tar.gz`

### 编译/测试

- 本轮只修改开发文档，未修改代码，未执行编译。

### 下一步

- 后续实现数据面时先打包/安装 `librkcrypto` 用户态库，并在板端验证 `/dev/crypto`、`librkcrypto_test -throughput` 和 SM4-OFB 数据帧 smoke test。
- 在代码实现前继续按要求备份将修改的 hostapd/wpa_supplicant/PWL crypto 文件，并只在 `pwl_crypto_ops` 后端层替换数据帧加密实现。

## 2026-06-15 安全移植 RK3568 BSP crypto 为可选外部模块

### 做了什么

- 复查 `doc/code/reademe.txt` 和 `doc/code/rockchip`，确认原始说明会覆盖内核 `drivers/crypto/rockchip/`、增加 `rockchip,rk3568-crypto` 的 `okay` DTS 节点，这条路径此前已经导致启动镜像风险。
- 新增独立 OpenWrt kernel package：`package/kernel/rk3568-crypto-bsp/`。
- 将 BSP Rockchip crypto v2 代码放入该包的 `src/` 下，用外部模块方式生成：
  - `rk3568_crypto_bsp.ko`
  - `kmod-rk3568-crypto-bsp_6.12.38-1_aarch64_generic.ipk`
- 明确安全边界：
  - 不修改 `target/linux/rockchip/patches-6.12`
  - 不新增或启用 RK3568 `crypto@fe380000` DTS 节点
  - 不覆盖内核原生 `drivers/crypto/rockchip`
  - 不写 `/etc/modules.d`，模块不会随启动镜像自动加载
  - 不构建 BSP `cryptodev_linux`，避免和现有 `kmod-cryptodev`/`/dev/crypto` 冲突
- 为了先验证数据面需要的对称/摘要路径，裁掉 BSP RSA/ECC/SM2 非对称路径，避免 `crypto_register_akcipher`、`rsa_parse_*` 等未启用符号导致外部模块链接失败。
- 在 `doc/code/reademe.txt` 顶部补充当前工程的安全移植入口说明。

### 修改文件

- `package/kernel/rk3568-crypto-bsp/Makefile`
- `package/kernel/rk3568-crypto-bsp/README.md`
- `package/kernel/rk3568-crypto-bsp/src/...`
- `doc/code/reademe.txt`
- `.config`：新增 `CONFIG_PACKAGE_kmod-rk3568-crypto-bsp=m`，只生成独立 ipk，不把模块装入启动镜像。

### 编译/测试

- 沙箱内编译先因 `fakeroot daemon: socket (Operation not permitted)` 失败；随后按要求提权执行 OpenWrt 包编译。
- 最终执行：
  `make package/kernel/rk3568-crypto-bsp/clean package/kernel/rk3568-crypto-bsp/compile V=s -j$(nproc)`
- 编译返回码 0。
- 产物：
  - `bin/targets/rockchip/armv8/packages/kmod-rk3568-crypto-bsp_6.12.38-1_aarch64_generic.ipk`
  - 大小 `21644` 字节
  - ipk 内只有 `lib/modules/6.12.38/rk3568_crypto_bsp.ko` 和控制文件，无 autoload 文件
- `modinfo` 显示：
  - `name: rk3568_crypto_bsp`
  - `depends:` 为空
  - `vermagic: 6.12.38 SMP mod_unload aarch64`

### 后续验证原则

- 不能直接把 `rockchip,rk3568-crypto` 节点加进正式启动 DTS。
- 若要板端验证，只能在已有可回滚镜像基础上手动安装该 ipk，并用独立测试 DTS/overlay 或临时节点验证 probe。
- 模块加载后先看 `dmesg`、`/proc/crypto` 是否出现 `*-rk`/`sm4` 相关算法，再决定是否接入 PWL 数据面。

## 2026-06-15 回退 RK3568 BSP crypto 内核启动路径

### 问题判断

- `doc/code/reademe.txt` 中的 Rockchip BSP crypto 集成方式会把 `rkcrypto/cryptodev_linux` 覆盖进内核 `drivers/crypto/rockchip/`，并新增 `rockchip,rk3568-crypto` 的 `okay` DTS 节点。
- 这套代码来自 BSP，不是当前 OpenWrt/LEDE 6.12 主线 Rockchip crypto 驱动路径；上一版按该方式接入后，内核镜像存在启动失败风险。
- 当前项目此前已经确认 RK3568 主控侧 SM4 硬件 offload 链路不完整，短期不应为了 SM4 强行启用这套 BSP 内核驱动。

### 修复

- 删除 `target/linux/rockchip/patches-6.12/116-arm64-dts-rockchip-rk3568-add-crypto-node.patch`，不再给 RK3568 启动 DTS 注入 `crypto@fe380000` 节点。
- 删除 `target/linux/rockchip/files-6.12/drivers/crypto/rockchip/` 下的 BSP `rkcrypto/cryptodev_linux` 覆盖，避免替换 Linux 6.12 原生 Rockchip crypto 目录。
- 删除 `target/linux/rockchip/files-6.12/include/uapi/linux/cryptodev.h` 和 `rk_cryptodev.h` 覆盖，避免 BSP cryptodev UAPI 混入内核头文件。
- 在 `doc/code/reademe.txt` 顶部补充警告，明确这份 BSP 说明只能作为参考，不能直接用于当前 RK3568/OpenWrt 6.12 正式启动镜像。

### 后续原则

- 当前数据面 SM4 继续按 `sm4-generic`/用户态库路径验证功能正确性。
- 若后续必须验证 Rockchip BSP crypto，需要单独分支、单独可回滚镜像，并先做最小 probe/模块加载验证，不能直接进入正式镜像。

## 2026-06-11 数据面硬件 SM4 方案补充

### 做了什么

- 根据板端已验证 OpenSSL `SM4-OFB` 用户态支持的进展，复核后续正式数据传输是否可以走硬件 SM4。
- 补充板端 `openssl speed -evp sm4-ofb` 结果：
  - 16 字节块：`9573300` ops / `2.99s`，约 `48.9 MiB/s`。
  - 64 字节块：`2799764` ops / `2.99s`，约 `57.1 MiB/s`。
  - 256 字节块：`729070` ops / 约 `3s`，约 `59.3 MiB/s`。
  - 1024 字节块：`183299` ops / `3.00s`，约 `59.7 MiB/s`。
  - 该结果证明用户态 OpenSSL/EVP 已能执行 `SM4-OFB`，但不能单独证明 RK3568 硬件 crypto engine 已参与。
- 结论写入开发计划：必须区分“OpenSSL/libcrypto 算法可用”“主控侧 crypto offload 可用”和“Wi-Fi 数据帧由驱动/固件硬件加密”三件事。
- 根据后续决策，正式数据面选型改为 `RK3568` 主控侧加密，禁用 Wi-Fi 芯片/驱动侧数据帧加密：
  - 不向 Wi-Fi 驱动/固件安装 WAPI/SMS4 数据 key。
  - 不复用 `CUSTOM_AUTH_VENDOR_SUBCMD_SET_KEY` 安装正式数据 key。
  - Wi-Fi 链路只作为 open/authorized 数据承载，SM4-OFB/CBC-MAC/PN/RSC 由主控侧 PWL crypto 完成。
- 在阶段 5“正式数据 key 安装”下补充数据面硬件 SM4 分阶段方案：
  - 使用可替换的 `pwl_crypto_ops` 后端跑通数据正确性、PN/RSC、MIC 和重放保护。
  - Linux Crypto API/OpenSSL EVP/`sm4-generic` 可作为主控侧后端，后续如出现 RK3568 可用硬件 SM4 再替换后端。
  - 保留 `openssl sm4-ofb` 作为用户态算法可用性验证，但不作为 Wi-Fi 数据帧硬件加密依据。

### 修改文件

- `doc/docs/wapi_three_way_handshake_design.md`
- `doc/log.md`

### 备份目录

- `/tmp/pwl_hs_20260611_hw_sm4_plan_prechange/`

### 编译/测试

- 本轮只更新开发计划和日志，未修改代码，未跑编译。

### 下一步

- 板端继续收集 `openssl list -cipher-algorithms | grep -i sm4` 和 `cat /proc/crypto | grep -i -A8 sm4`，用于选择主控侧 crypto 后端。
- 实现正式数据 key 安装时，只建立主控侧 PWL crypto 上下文，不下发 Wi-Fi 数据加密 key。

## 2026-06-03 AP 驱动端 STA authorized 标志同步修复

### 做了什么

- 根据 STA 新日志确认：
  - `CTRL-EVENT-CONNECTED` 已发出。
  - `PW_HS_NET[wlan0]: driver supp_port authorized ret=0; DHCPv4 data path should be open` 已出现，说明 STA 侧 nl80211 受控端口已经打开。
- 继续复查 AP 侧 MSG3 完成后的授权路径，发现此前 `pwl_hs_ap_authorize_sta()` 只调用 `ap_sta_set_authorized()`：
  - 该函数会更新 hostapd 内存中的 `WLAN_STA_AUTHORIZED`，并打印 `AP-STA-CONNECTED`/ubus 通知。
  - 但它本身不负责把 `WPA_STA_AUTHORIZED` 同步给内核驱动。
  - 标准 open 关联路径会在 `ap_sta_set_authorized()` 后调用 `hostapd_set_sta_flags()`；802.1X 授权路径会调用 `hostapd_set_authorized()` 来设置驱动端 port authorized。
- 在 PWL AP MSG3 完成路径补上驱动端授权同步：
  - 保留原有 `ap_sta_set_authorized()`，确保 hostapd/ubus/日志状态正确。
  - 新增 `hostapd_set_authorized(hapd, sta, 1)`，直接向驱动同步 `WPA_STA_AUTHORIZED`。
  - 新增 `PWL_HS_AP_DATA` 日志打印驱动同步结果、`ret`、`errno`、hostapd authorized 状态。

### 现场判断

- AP 侧新日志应出现：
  - `PWL_HS_AP_DATA[...]: driver port authorized for STA ... ret=0 ...; DHCPv4 frames may pass AP`
- 如果 AP 侧这行 `ret=0`，同时 STA 侧也有 `driver supp_port authorized ret=0`，但仍没有 IPv4，下一步就查 netifd/udhcpc 是否启动，以及 DHCP Discover/Offer 是否在链路上出现。
- 如果 AP 侧这行失败，说明问题在 AP 驱动端 STA authorized 标志同步，需要继续看 `errno` 和 nl80211/driver 返回。

### 修改文件

- `build_dir/target-aarch64_generic_musl/hostapd-full-internal/hostapd-2023-06-22-599d00be/src/ap/hostapd.c`
- `doc/log.md`

### 备份目录

- `../wxtcode_backup/pwl_hs_20260603_174557_ap_drv_sta_flags/prechange_files.tar.gz`

### 编译/测试

- 按开发规范未先跑沙箱编译，直接提权执行：
  `make package/network/services/hostapd/compile V=s -j$(nproc)`
- 提权编译返回码为 0，日志为 `/tmp/pwl_hs_ap_drv_sta_flags_compile_escalated.log`。
- 最新相关打包产物：
  - `bin/packages/aarch64_generic/base/hostapd_2023-06-22-599d00be-1.2_aarch64_generic.ipk`，时间 `2026-06-03 17:48:53 +0800`，大小 `478413`。
  - `bin/packages/aarch64_generic/base/wpa-supplicant_2023-06-22-599d00be-1.2_aarch64_generic.ipk` 本轮无 STA 源码变更，时间保持 `2026-06-03 17:37:48 +0800`，大小 `491815`。
  - 打包目录中的 `usr/sbin/hostapd` 时间 `2026-06-03 17:48:53 +0800`。
- 已对打包目录 stripped 二进制做字符串检查，并直接从 `hostapd_2023-06-22-599d00be-1.2_aarch64_generic.ipk` 的 `data.tar.gz` 解出 `usr/sbin/hostapd` 复查，确认包含：
  - `PWL_HS_AP_DATA[%s]: driver port authorized for STA ... ret=0 ...; DHCPv4 frames may pass AP`
  - `PWL_HS_AP_DATA[%s]: driver port authorize failed for STA ... ret=%d errno=%d ...`

## 2026-06-03 STA IPv4 获取失败定位与驱动受控端口兜底授权

### 做了什么

- 根据现场日志确认三帧握手已经完成，STA 侧已经打印：
  - `PW_HS: PWL three-way handshake completed successfully`
  - `CTRL-EVENT-CONNECTED - Connection to ... completed`
  - `PW_HS_NET[wlan0]: after WPA_COMPLETED wpa_state=COMPLETED ...`
- 继续追代码定位 IPv4 不出现的边界：
  - OpenWrt 的 IPv4 地址不是 PWL 三次握手分配的，而是连接完成后由 netifd 对对应 network/proto 启动 `udhcpc` 获取。
  - `wpa_supplicant_set_state(WPA_COMPLETED)` 会打印 `CTRL-EVENT-CONNECTED`、清 `new_connection`、调用 `wpa_drv_set_operstate(wpa_s, 1)`。
  - 当前编译启用了 `IEEE8021X_EAPOL`，因此 `wpa_supplicant_set_state(WPA_COMPLETED)` 内部不会直接调用 `wpa_drv_set_supp_port(wpa_s, 1)`。
  - 标准 WPA/802.1X 流程通常由 EAPOL 状态机进入 AUTHENTICATED 后通过 `wpa_supplicant_port_cb()` 调用 `wpa_drv_set_supp_port()`；PWL 是自定义三帧完成点，不能只靠已有 INFO 日志判断驱动受控端口一定已打开。
- 在 STA 侧 `pw_hs_complete()` 增加明确兜底：
  - 先通知 EAPOL：`portEnabled=1`、`portValid=1`、`eapSuccess=1`。
  - 随后显式调用 `wpa_drv_set_supp_port(wpa_s, 1)`，让 nl80211 对当前 AP 设置 `NL80211_STA_FLAG_AUTHORIZED`。
  - 新增 `PW_HS_NET` 日志区分 EAPOL 通知完成、驱动端口授权成功、驱动端口授权失败。

### 现场判断

- 如果新日志出现 `driver supp_port authorized ret=0; DHCPv4 data path should be open`，但仍没有 IPv4，下一步重点查板端 netifd/udhcpc 和 DHCP Offer：
  - wireless STA 所属 network 是否是 `proto dhcp`。
  - `ps | grep udhcpc` 是否有该接口对应进程。
  - `logread | grep -E 'netifd|udhcpc|wlan0|DHCP'` 是否有 Discover/Offer/timeout。
  - AP/上游是否实际提供 DHCPv4。
- 如果新日志出现 `driver supp_port authorization failed ret=...`，则问题仍在 STA 驱动受控端口授权路径，需要继续查 nl80211 `SET_STATION` 返回码。

### 修改文件

- `build_dir/target-aarch64_generic_musl/hostapd-supplicant-full-internal/hostapd-2023-06-22-599d00be/wpa_supplicant/pw_three_way_handshake.c`
- `doc/log.md`

### 备份目录

- `../wxtcode_backup/pwl_hs_20260603_173354_sta_ipv4_supp_port/prechange_files.tar.gz`

### 编译/测试

- 按开发规范未先跑沙箱编译，直接提权执行：
  `make package/network/services/hostapd/compile V=s -j$(nproc)`
- 提权编译返回码为 0，日志为 `/tmp/pwl_hs_sta_ipv4_supp_port_compile_escalated.log`。
- 最新相关打包产物：
  - `bin/packages/aarch64_generic/base/wpa-supplicant_2023-06-22-599d00be-1.2_aarch64_generic.ipk`，时间 `2026-06-03 17:37:48 +0800`，大小 `491815`。
  - `bin/packages/aarch64_generic/base/hostapd_2023-06-22-599d00be-1.2_aarch64_generic.ipk` 本轮无 AP 源码变更，时间保持 `2026-06-03 17:16:21 +0800`，大小 `478123`。
  - 打包目录中的 `usr/sbin/wpa_supplicant` 时间 `2026-06-03 17:37:48 +0800`。
- 已对打包目录 stripped 二进制做字符串检查，并直接从 `wpa-supplicant_2023-06-22-599d00be-1.2_aarch64_generic.ipk` 的 `data.tar.gz` 解出 `usr/sbin/wpa_supplicant` 复查，确认包含：
  - `PW_HS_NET[%s]: EAPOL port notified portEnabled=1 portValid=1 eapSuccess=1`
  - `PW_HS_NET[%s]: driver supp_port authorized ret=%d; DHCPv4 data path should be open`
  - `PW_HS_NET[%s]: driver supp_port authorization failed ret=%d; DHCPv4 data frames may still be blocked`

## 2026-06-03 AP per-STA 状态机补齐与 STA IPv4/DHCP 诊断日志

### 做了什么

- 复查当前三帧握手状态机：
  - STA 侧已经有 `INIT -> MSG1_SENT -> MSG2_RECEIVED -> MSG3_SENT -> COMPLETED`，并在 `pw_hs_complete()` 中调用 `wpa_supplicant_set_state(WPA_COMPLETED)` 和 EAPOL 端口授权。
  - AP 侧此前只有 MSG1/MSG3 分支处理和 MSG2 发送，没有 per-STA 状态上下文；三帧能通，但 AP 不能明确约束 `MSG2_SENT -> COMPLETED`。
- 在 AP 侧 `hostapd.c` 增加轻量 per-STA 状态表，最多记录 32 个 STA：
  - MSG1/PWL_AuthReq 通过 MIC 校验后创建或更新上下文，状态置 `MSG1_RCVD`。
  - MSG2 发送成功后状态置 `MSG2_SENT`。
  - MSG3/PWL_AuthConf 只有在上下文状态为 `MSG2_SENT` 时接受，随后状态置 `COMPLETED`。
  - 对重传 MSG1、完成后重新收到 MSG1、无上下文 MSG3、状态不匹配 MSG3、重复 MSG3 均打印 `PWL_HS_AP_SM` 日志。
  - AP 侧 MSG3 完成后尝试把 hostapd `sta_info` 标为 authorized；若本来已 authorized 或找不到 `sta_info`，日志中明确打印。
- 在 STA 侧 `pw_hs_complete()` 增加 `PW_HS_NET` 诊断日志：
  - 打印进入 `WPA_COMPLETED` 前后的 `wpa_state`、`new_connection`、`current_ssid_id`、`key_mgmt`。
  - 明确说明 PWL 三次握手只负责二层握手和端口授权，不分配 IPv4；OpenWrt IPv4 地址需要 netifd 在 `CTRL-EVENT-CONNECTED` 后启动 `udhcpc` 获取。
  - 说明 `wlan0` 看到 IPv6 link-local 是接口 up 后内核自动行为，不代表 IPv4 DHCP 成功。

### 修改文件

- `build_dir/target-aarch64_generic_musl/hostapd-full-internal/hostapd-2023-06-22-599d00be/src/ap/hostapd.c`
- `build_dir/target-aarch64_generic_musl/hostapd-supplicant-full-internal/hostapd-2023-06-22-599d00be/wpa_supplicant/pw_three_way_handshake.c`
- `doc/log.md`

### 备份目录

- `../wxtcode_backup/pwl_hs_20260603_171118_ap_sm_ipv4_diag/prechange_files.tar.gz`

### 编译/测试

- 按开发规范未先跑沙箱编译，直接提权执行：
  `make package/network/services/hostapd/compile V=s -j$(nproc)`
- 提权编译返回码为 0，日志为 `/tmp/pwl_hs_ap_sm_ipv4_diag_compile_escalated.log`。
- 最新打包产物：
  - `bin/packages/aarch64_generic/base/hostapd_2023-06-22-599d00be-1.2_aarch64_generic.ipk`，时间 `2026-06-03 17:16:21 +0800`，大小 `478123`。
  - `bin/packages/aarch64_generic/base/wpa-supplicant_2023-06-22-599d00be-1.2_aarch64_generic.ipk`，时间 `2026-06-03 17:16:29 +0800`，大小 `491769`。
  - 打包目录中的 `usr/sbin/hostapd` 时间 `2026-06-03 17:16:21 +0800`，大小 `987423`。
  - 打包目录中的 `usr/sbin/wpa_supplicant` 时间 `2026-06-03 17:16:29 +0800`，大小 `987241`。
- 已对打包目录 stripped 二进制做字符串检查：
  - `hostapd` 包含 `PWL_HS_AP_SM`、`MSG2_SENT`、`valid MSG3/PWL_AuthConf`。
  - `wpa_supplicant` 包含 `PW_HS_NET`、`CTRL-EVENT-CONNECTED`、`udhcpc`、`IPv6 link-local`。

### IPv6/IPv4 现场判断

- 如果 STA 完成三帧后 `wlan0` 只有 `inet6 fe80::...`，这通常不是握手帧问题，而是 IPv4 DHCP 没有跑起来或没有拿到 DHCP Offer。
- 板端应检查：
  - wpa_supplicant 日志是否有 `CTRL-EVENT-CONNECTED` 和 `PW_HS_NET[wlan0]: after WPA_COMPLETED ...`。
  - OpenWrt 里无线 STA 所属 network 是否配置为 `proto dhcp`，而不是只启用了 IPv6/DHCPv6。
  - `ps | grep udhcpc` 是否有针对 `wlan0` 或对应 logical interface 的 `udhcpc`。
  - `logread | grep -E 'udhcpc|netifd|wlan0|CTRL-EVENT-CONNECTED'` 是否能看到 DHCP Discover/Offer/timeout。
  - AP/上游是否实际提供 DHCPv4 服务；IPv6 link-local 不需要 DHCPv4，接口 up 后内核会自动生成。

## 2026-06-03 AP 生成发送 MSG2 并对齐 STA 解析日志

### 做了什么

- 在 AP 侧 `hostapd.c` 补上 MSG1 命中后的 MSG2 生成和发送路径：AP 收到并解析出 PDF MSG1/PWL_AuthReq 后，直接构造 PDF 格式 MSG2 并通过 `wapi_l2/l2_packet_send` 发回 STA。
- AP MSG2 外层格式保持为 `PC || PN || CipherFrameBody || MIC`；内层明文 FrameBody 为 `AA AA 03 00 00 00 88 B4 00 00 || Vendor IE/Fragment IE || PWL IE set`。
- AP MSG2 的 PWL IE set 当前包含 `PWL_StdIE`、`PWL_AuthRes`、`PWL_BNotify`；其中 `PWL_AuthRes` 先使用固定联调 stub `PW_HANDSHAKE_MSG2`，日志中明确打印 `auth_res_source=fallback_fixed_stub`。当前固定测试模式下还没有接入真实 `PWL_GetAPAuthRes()` 输出。
- AP 侧新增 `PWL_HS_AP_MSG2_TX_BUILD`、`PWL_HS_AP_MSG2_TX`、`PWL_HS_AP_MSG2_TX_RESULT`、`PWL_HS_AP_MSG2_TX_FAIL` 日志，打印 MSG2 的 PWL IE 组成、PN、明文 FrameBody、密文 FrameBody、MIC 摘要、以太网发送长度和发送返回值。
- STA 侧 `pw_three_way_handshake.c` 的接收解析日志对齐 AP 风格：
  - `PW_HS_STA_PDF_OUTER` 打印 PC、PN、CipherFrameBody、MIC、MIC scope 和校验结果。
  - `PW_HS_STA_PDF_INNER` 打印 DSAP、SSAP、Control、tunnel、EtherType、Version，以及 Vendor IE/Fragment IE 重组情况。
  - `PW_HS_STA_PDF_IE` 打印每个 PWL IE 的 tag/name/VarLen/info_len 和摘要。
  - `PW_HS_STA_HANDSHAKE_RX` 在 MSG2 通过 MIC 校验后打印醒目接收块，便于和 AP 侧日志同风格对照。
- STA 收到合法 MSG2 后仍沿用现有状态机进入 `MSG2_RECEIVED`，随后生成并发送 MSG3；本轮重点是补通 AP MSG2 发送和 STA 侧 MSG2 解析可观测性。

### 修改文件

- `build_dir/target-aarch64_generic_musl/hostapd-full-internal/hostapd-2023-06-22-599d00be/src/ap/hostapd.c`
- `build_dir/target-aarch64_generic_musl/hostapd-supplicant-full-internal/hostapd-2023-06-22-599d00be/wpa_supplicant/pw_three_way_handshake.c`
- `doc/log.md`

### 备份目录

- `../wxtcode_backup/pwl_hs_20260603_164141_ap_msg2_sta_log/prechange_files.tar.gz`

### 编译/测试

- 按开发规范未先跑沙箱编译，直接提权执行：
  `make package/network/services/hostapd/compile V=s -j$(nproc)`
- 提权编译返回码为 0，日志为 `/tmp/pwl_hs_ap_msg2_sta_log_compile_escalated.log`。
- 最新打包产物：
  - `bin/packages/aarch64_generic/base/hostapd_2023-06-22-599d00be-1.2_aarch64_generic.ipk`，时间 `2026-06-03 16:54:16 +0800`，大小 `476860`。
  - `bin/packages/aarch64_generic/base/wpa-supplicant_2023-06-22-599d00be-1.2_aarch64_generic.ipk`，时间 `2026-06-03 16:54:24 +0800`，大小 `491421`。
  - 打包目录中的 `usr/sbin/hostapd` 时间 `2026-06-03 16:54:15 +0800`，大小 `987423`。
  - 打包目录中的 `usr/sbin/wpa_supplicant` 时间 `2026-06-03 16:54:24 +0800`，大小 `987241`。
- 已对打包目录 stripped 二进制做字符串检查：
  - `hostapd` 包含 `PWL_HS_AP_MSG2_TX`、`PWL_HS_AP_MSG2_TX_BUILD`、`BUILDING MSG2 NOW`。
  - `wpa_supplicant` 包含 `PW_HS_STA_PDF_OUTER`、`PW_HS_STA_PDF_INNER`、`PW_HS_STA_PDF_IE`、`PW_HS_STA_HANDSHAKE_RX`。
  - 源码和打包后二进制均已确认没有 `PWLOL` 日志笔误残留，接收块统一为 `PDF PWL`。

### 下一步

- 安装/烧录本轮新的 `hostapd` 与 `wpa-supplicant` 后，AP 侧 grep `PWL_HS_AP_MSG2_TX_RESULT` 确认 MSG2 发送返回值；STA 侧 grep `PW_HS_STA_HANDSHAKE_RX`、`PW_HS RX: received valid MSG2`、`PW_HS TX frame: msg=MSG3` 确认 MSG2 解析和 MSG3 发送。
- 如果 MSG2 已能到达 STA，下一步应把 AP 侧 `PWL_AuthRes` 从固定 stub 切到真实 `PWL_GetAPAuthRes()` 输出，并补 per-STA 握手上下文。

## 2026-06-03 按 PDF 重构 MSG1 帧结构并增强 AP PDF 解析日志

### 做了什么

- 按用户确认的分层修正文档和图：外层为 `MAC Header || PC || PN || Protected FrameBody || MIC || FCS`；内层 `DSAP/SSAP/Control/Ethernet tunnel/EtherType/Version/EID/Length/OUI/OUI_TYPE/PWL 信息元素` 位于 `PN` 和 `MIC` 之间。
- 更新 `wapi_three_way_handshake_design.md`、`pwl_hs_frame_structure.svg`、`wapi_l2_carrier.svg`、`pwl_three_way_sequence.svg`，删除正式帧中自定义 `MsgType/Seq/SessionId/BodyLen` 头的误导描述；MSG1/MSG2/MSG3 仅作为状态机命名，帧内通过 PWL 信息元素判断。
- STA 侧 `pw_hs_common.h` 补齐 PDF/PWL 常量：`OUI=00:E0:FC`、Vendor IE `0xDD`、Fragment IE `0xF2`、`PWL_StdIE/PWL_AuthAlg/PWL_AuthReq/AuthRes/AuthConf/BNotify/BRes` tag。
- STA 侧 `pw_three_way_handshake.c` 将 MSG1 改为 PDF 风格：
  - 外层提交 payload 为 `PC(0x41 0x00) || PN(16) || CipherFrameBody || MIC(16)`。
  - 内层明文 FrameBody 为 `AA AA 03 00 00 00 88 B4 00 00 || Vendor IE/Fragment IE || PWL IE set`。
  - MSG1 的 PWL IE set 包含 `PWL_StdIE`、`PWL_AuthAlg`、`PWL_AuthReq`；`PWL_AuthReq`、`SelectedAA`、PN 优先从 `global_get_pwl_sta_auth_ctx()` 缓存的 `PWL_GetSTAAuthReq()` 输出获取，缺失时使用明显 fallback marker 继续联调。
  - 已实现 PDF VarLen 编码和 0xDD/0xF2 二次封装分片，避免大 AuthReq 超过单个 Vendor IE。
- STA/AP 联调 key 统一为 `PWL_FIXED_TEST_KEY_BYTES` 拆分：前 16 字节 SM4-OFB，后 16 字节 CBC-MAC；`MSG_INFO` 只打印摘要，不打印完整 key。
- AP 侧 `hostapd.c` 重写 `wapi_rx_receive()` 后的 PWL dispatcher：
  - 外层按 `PC/PN/CipherFrameBody/MIC` 定位，不再解析旧 `Version/MsgType/Seq/SessionId/BodyLen` 头。
  - 解密后打印 `PWL_HS_AP_PDF_INNER`：DSAP、SSAP、Control、tunnel、EtherType、Version。
  - 打印 `PWL_HS_AP_PDF_IE`：每个二次封装 IE、每个 PWL IE 的 tag/name/VarLen 字节数/info_len/摘要。
  - 收到 MSG1 时打印醒目的 `PWL_HS_AP_MSG1_HIT ... AP GOT PDF MSG1/PWL_AuthReq ...`，包含 `auth_req_len`、`stdie`、`auth_alg`。
  - carrier 探测日志改为 `available/present/match`，避免把外层 `PC=0x41` 误报成 SNAP present。

### 修改文件

- `build_dir/target-aarch64_generic_musl/hostapd-supplicant-full-internal/hostapd-2023-06-22-599d00be/wpa_supplicant/pw_hs_common.h`
- `build_dir/target-aarch64_generic_musl/hostapd-supplicant-full-internal/hostapd-2023-06-22-599d00be/wpa_supplicant/pw_three_way_handshake.c`
- `build_dir/target-aarch64_generic_musl/hostapd-full-internal/hostapd-2023-06-22-599d00be/src/ap/hostapd.c`
- `doc/docs/wapi_three_way_handshake_design.md`
- `doc/docs/diagrams/pwl_hs_frame_structure.svg`
- `doc/docs/diagrams/wapi_l2_carrier.svg`
- `doc/docs/diagrams/pwl_three_way_sequence.svg`
- `doc/log.md`

### 备份目录

- `../wxtcode_backup/pwl_hs_20260603_153435_doc_frame_layer_fix/prechange_files.tar.gz`
- `../wxtcode_backup/pwl_hs_20260603_154819_pdf_frame_restructure/prechange_files.tar.gz`
- `../wxtcode_backup/pwl_hs_20260603_160159_pdf_msg1_ap_parse/prechange_files.tar.gz`
- `../wxtcode_backup/pwl_hs_20260603_163240_sequence_diagram_fix/prechange_files.tar.gz`

### 编译/测试

- 按规范未先跑沙箱编译，直接提权执行：
  `make package/network/services/hostapd/compile V=s -j$(nproc)`
- 提权编译返回码为 0，日志为 `/tmp/pwl_hs_pdf_msg1_ap_parse_compile_escalated.log`。
- 最新打包产物：
  - `bin/packages/aarch64_generic/base/hostapd_2023-06-22-599d00be-1.2_aarch64_generic.ipk`，时间 `2026-06-03 16:24:34 +0800`，大小 `475473`。
  - `bin/packages/aarch64_generic/base/wpa-supplicant_2023-06-22-599d00be-1.2_aarch64_generic.ipk`，时间 `2026-06-03 16:24:42 +0800`，大小 `491189`。
  - 打包目录中的 `usr/sbin/hostapd` 和 `usr/sbin/wpa_supplicant` 也为本轮 16:24 产物。
- 已对打包目录 stripped 二进制做 `strings` 检查：
  - `hostapd` 包含 `PWL_HS_AP_PDF_OUTER`、`PWL_HS_AP_PDF_INNER`、`PWL_HS_AP_PDF_IE`、`AP GOT PDF MSG1/PWL_AuthReq`。
  - `wpa_supplicant` 包含 `frame_format=pdf_outer_inner`、`MSG1 PDF IE set`、`PWL_AuthReq`、`mic_scope=pc_pn_plain_framebody`。

### 下一步

- 烧录/安装新的 `hostapd` 和 `wpa-supplicant` 后，STA 侧 grep `PW_HS MSG1 PDF`、`frame_format=pdf_outer_inner`；AP 侧 grep `PWL_HS_AP_PDF_OUTER`、`PWL_HS_AP_PDF_INNER`、`PWL_HS_AP_PDF_IE`、`PWL_HS_AP_MSG1_HIT`。
- 当前仍只做到 AP 收到并解析 MSG1；AP 生成 MSG2、per-STA 状态机和 UKey/PWL `PWL_GetAPAuthRes()` 调用仍是下一步。

## 2026-06-03 MSG1 改为设计版握手帧并增强 AP 字段解析

### 做了什么

- 按开发方案把 STA 侧 PWL-HS payload 从旧 `PC/PN/Version/EID/Length/OUI/OUI_TYPE/CipherBody/MIC` 改为设计版 `PC/PN/Version/MsgType/Seq/SessionId/BodyLen/CipherBody/MIC`。
- STA 组 MSG1 时明确写入 `MsgType=1`、`Seq=retry_count`、16 字节 `SessionId` 和 2 字节网络序 `BodyLen`；当前 PlainBody 仍保留 `PW_HANDSHAKE_MSG1\0` 调试内容，所以 MSG1 payload 长度为 `40 + 18 + 16 = 74` 字节。
- STA 侧 MIC 计算/验证统一为 `PC || PN || Version || MsgType || Seq || SessionId || BodyLen || PlainBody`，并在日志中打印 `frame_format=design`、`MsgType`、`Seq`、`SessionId` 摘要和 `BodyLen`。
- AP 侧 `wapi_rx_receive()` 增加外层 carrier 探测日志，打印 Ethernet probe 和 SNAP probe；如果收到的 buffer 中包含 SNAP，会逐项打印 `DSAP/SSAP/Control/SNAP OUI/EtherType`，如果 socket 已经直接给出 `0x88B4` payload，则打印 `carrier_snap_probe present=0` 后继续解析 PWL-HS payload。
- AP 侧 `pwl_hs_ap_dispatch()` 改为按设计版头解析 `PC/PN/Version/MsgType/Seq/SessionId/BodyLen/CipherBody/MIC`，逐项打印 `design_header`、`design_layout`、PN/SessionId/CipherBody/MIC 摘要、解密后的 PlainBody、计算 MIC 和 MIC 校验结果。
- AP 收到 MSG1 后的醒目日志改为 `AP GOT DESIGN MSG1`，并保留当前“MSG2 hook should run here”的提示；本轮仍未实现 AP 生成/发送 MSG2 的状态机。
- 在开发方案 `9.1 Codex 执行约束` 中加入编译/打包规则：`make package/network/services/hostapd/compile V=s -j$(nproc)` 必须直接提权执行，不再先跑沙箱编译。

### 修改文件

- `build_dir/target-aarch64_generic_musl/hostapd-supplicant-full-internal/hostapd-2023-06-22-599d00be/wpa_supplicant/pw_hs_common.h`
- `build_dir/target-aarch64_generic_musl/hostapd-supplicant-full-internal/hostapd-2023-06-22-599d00be/wpa_supplicant/pw_three_way_handshake.c`
- `build_dir/target-aarch64_generic_musl/hostapd-full-internal/hostapd-2023-06-22-599d00be/src/ap/hostapd.c`
- `doc/docs/wapi_three_way_handshake_design.md`
- `doc/log.md`

### 备份目录

- `../wxtcode_backup/pwl_hs_20260603_145002_design_msg1_frame/prechange_files.tar.gz`

### 编译/测试

- 按最新开发规范，未执行沙箱编译；直接提权执行 `make package/network/services/hostapd/compile V=s -j$(nproc)`。
- 提权编译返回码为 0，日志为 `/tmp/pwl_hs_design_msg1_frame_compile_escalated.log`。
- `hostapd` 已重新生成，时间为 `2026-06-03 15:05:05 +0800`；`wpa_supplicant` 已重新生成，时间为 `2026-06-03 15:05:14 +0800`。
- `hostapd.ipk` 时间为 `2026-06-03 15:05:06 +0800`，`wpa-supplicant.ipk` 时间为 `2026-06-03 15:05:17 +0800`，`hostapd-common.ipk` 时间为 `2026-06-03 15:05:05 +0800`。
- 已用 `strings` 检查二进制：`hostapd` 包含 `design_header`、`carrier_snap_probe`、`AP GOT DESIGN MSG1`；`wpa_supplicant` 包含 `frame_format=design`、`SessionId field`、`BodyLen field`。
- 编译日志仍有既有 warning：`MAX_RETURN_SIZE` 重定义，以及 `MY_KEY_MGMT: security_device_init:%s` 使用 int 参数；本轮未引入 fatal 编译错误。

### 下一步

- 烧录/安装新的 `wpa-supplicant` 和 `hostapd` 后，STA 侧 MSG1 发送日志应显示 `frame_format=design`，payload 长度应从旧的 `60` 变为 `74`。
- AP 侧 grep `PWL_HS_AP_FRAME_DETAIL` 应能看到 carrier probe、`design_header msg_type=MSG1(1)`、`session_id`、`body_len=18`、MIC 校验结果和 PlainBody marker 交叉检查。
- 下一步需要实现 AP per-STA 握手状态机和 MSG2 发送，否则 STA 仍会在 MSG1 后等待 MSG2 并超时重试。

## 2026-06-03 AP 解析真实握手帧内容并打印

### 做了什么

- 查看 `doc/docs/wapi_three_way_handshake_design.md`，确认方案中有三次握手状态机机制：STA 发 MSG1 后进入 `MSG1_SENT`；AP 收 MSG1 后应创建 per-STA 上下文、发送 MSG2 并进入 `MSG2_SENT`；AP 收 MSG3 后校验上下文并进入 `COMPLETED`。
- 对照当前代码确认：AP 侧目前还没有真正 per-STA 状态机和 MSG2 生成逻辑，当前 `hostapd.c` 只负责收到 `0x88B4` 后解析、解密、验 MIC，并根据解密明文里的 legacy marker 识别 MSG1/MSG3。
- 增强 AP 端帧内容解析日志，新增 `PWL_HS_AP_FRAME_DETAIL` 前缀，逐项打印 PC、PN 摘要、Version、EID、Length、OUI、OUI_TYPE、raw/payload/expected/cipher/MIC 长度、ciphertext 摘要、received/calculated MIC 摘要。
- 增强解密后 PlainBody 解析日志：当前 STA 实际发送的是 `PW_HANDSHAKE_MSG1\0` 这类 legacy string marker，AP 会打印 `format=legacy-string`、`inferred_msg=MSG1`、`msg_type_encoded=absent`、`seq=absent`、`session_id=absent`，明确说明当前帧还没有携带方案设计里的 `MsgType/Seq/SessionId` TLV。
- 如果后续 PlainBody 变成 TLV，AP 会尝试按 `Type(1) + Length(2) + Value` 打印 TLV 索引、offset、type、len 和 value 摘要；如果不是 TLV，会打印 opaque/unknown。

### 修改文件

- `build_dir/target-aarch64_generic_musl/hostapd-full-internal/hostapd-2023-06-22-599d00be/src/ap/hostapd.c`
- `doc/log.md`

### 备份目录

- `../wxtcode_backup/pwl_hs_20260603_143506_ap_frame_detail_parse/prechange_files.tar.gz`

### 编译/测试

- 沙箱内执行 `make package/network/services/hostapd/compile V=s -j$(nproc)`，`hostapd.c` 编译和 `hostapd` 链接通过；打包阶段仍因沙箱 fakeroot 权限失败，日志为 `/tmp/pwl_hs_ap_frame_detail_parse_compile.log`。
- 提权重跑同一编译目标通过，返回码为 0，日志为 `/tmp/pwl_hs_ap_frame_detail_parse_compile_escalated.log`。
- `hostapd` 已重新生成，二进制时间为 `2026-06-03 14:38:13 +0800`，`hostapd.ipk` 时间为 `2026-06-03 14:39:08 +0800`，`hostapd-common.ipk` 时间为 `2026-06-03 14:39:07 +0800`。
- 已直接解包 `hostapd.ipk` 内的 `usr/sbin/hostapd`，确认包含 `PWL_HS_AP_FRAME_DETAIL`、`msg_type_encoded=absent` 和 `current frame does not carry design MsgType/Seq/SessionId TLVs` 等新增日志字符串。
- 编译日志中仍有既有 warning：`MAX_RETURN_SIZE` 重定义，以及 `MY_KEY_MGMT: security_device_init:%s` 使用 int 参数；本轮解析日志增强未引入新的 fatal 编译错误。

### 下一步

- 烧录/安装新的 `hostapd` 后，AP 侧 grep `PWL_HS_AP_FRAME_DETAIL`，应能看到 MSG1 帧头字段、长度、PN/MIC 摘要、解密后的 `PW_HANDSHAKE_MSG1` legacy marker。
- 下一步要真正推进握手，需要按方案补 AP per-STA 状态机和 MSG2 发送逻辑，并同步改 STA/AP 帧格式，让帧内真正携带 `MsgType/Seq/SessionId` 或 TLV body。

## 2026-06-02 AP 收到握手帧后的醒目日志增强

### 做了什么

- 按现场调试要求增强 AP 端收到 PWL/WAPI 三次握手帧后的日志可见性。
- 在 `wapi_rx_receive()` 收到原始 `0x88B4` 帧时增加三行醒目日志块，前缀为 `PWL_HS_AP_RX_HIT`，直接打印 AP 收到原始帧、STA MAC 和 raw length。
- 在 AP 解析、解密并计算 MIC 后增加 `PWL_HS_AP_HANDSHAKE_RX` 日志块，直接打印握手消息类型、STA MAC、MIC 是否 OK、payload 长度、是否剥离 Ethernet/LLC-SNAP 头等关键信息。
- 对 MIC 不匹配增加 `PWL_HS_AP_MIC_FAIL` 醒目前缀；对 MSG1/MSG3 分别增加 `PWL_HS_AP_MSG1_HIT` 和 `PWL_HS_AP_MSG3_HIT`，便于现场 grep 判断 AP 是否真正收到 STA 握手帧。
- 保留原有 `PWL_HS_AP[...]` 摘要日志和 `MSG_MSGDUMP` 原始帧 dump，不改变 AP 解析、解密、MIC 校验和 MSG1/MSG3 分发逻辑。

### 修改文件

- `build_dir/target-aarch64_generic_musl/hostapd-full-internal/hostapd-2023-06-22-599d00be/src/ap/hostapd.c`
- `doc/log.md`

### 备份目录

- `../wxtcode_backup/pwl_hs_20260602_203846_ap_rx_log_banner/prechange_files.tar.gz`

### 编译/测试

- 沙箱内执行 `make package/network/services/hostapd/compile V=s -j$(nproc)`，`hostapd.c` 编译和 `hostapd` 链接通过；打包阶段仍因沙箱 fakeroot 权限失败，日志为 `/tmp/pwl_hs_ap_rx_log_banner_compile.log`。
- 提权重跑同一编译目标通过，返回码为 0，日志为 `/tmp/pwl_hs_ap_rx_log_banner_compile_escalated.log`。
- `hostapd` 已重新生成，二进制时间为 `2026-06-02 20:46:35 +0800`，`hostapd.ipk` 时间为 `2026-06-02 20:54:43 +0800`，`hostapd-common.ipk` 时间为 `2026-06-02 20:54:42 +0800`。
- 编译日志中仍有既有 warning：`MAX_RETURN_SIZE` 重定义，以及 `MY_KEY_MGMT: security_device_init:%s` 使用 int 参数；本轮日志增强未引入新的 fatal 编译错误。

### 下一步

- 烧录/安装新的 `hostapd` 后，AP 侧直接 grep `PWL_HS_AP_RX_HIT` 判断是否收到原始 `0x88B4`，grep `PWL_HS_AP_HANDSHAKE_RX` 判断是否解析出握手消息。
- 如果收到 MSG1，应出现 `PWL_HS_AP_MSG1_HIT[...] AP GOT MSG1 FROM STA ...`；后续继续补 AP 生成 MSG2 的实际发送逻辑。

## 2026-06-02 STA 关联成功后强制进入握手

### 做了什么

- 按现场要求继续放宽 STA 端进入三次握手的条件：只要 `EVENT_ASSOC` 成功拿到关联结果，就启动 `pw_hs_start()`，不再把 open-system key_mgmt 或 PWL_AEAD IE 识别结果作为进入握手的硬门槛。
- 保留 PWL_AEAD 检测作为诊断日志，打印 `pwl_aead=0/1`，但无论该值如何都会继续进入握手。
- 关联成功后会打印 driver BSSID、缓存 BSSID、pending BSSID、`current_bss` 指针和 `key_mgmt`，然后取消默认 auth timeout，进入自定义三次握手并发送 MSG1。
- `pw_hs_start()` 成功后立即 `return`，避免继续落入默认 `WPA_COMPLETED` 分支。

### 修改文件

- `build_dir/target-aarch64_generic_musl/hostapd-supplicant-full-internal/hostapd-2023-06-22-599d00be/wpa_supplicant/events.c`
- `doc/log.md`

### 备份目录

- `../wxtcode_backup/pwl_hs_20260602_174602_assoc_always_start/prechange_files.tar.gz`

### 编译/测试

- 沙箱内执行 `make package/network/services/hostapd/compile V=s -j$(nproc)`，`events.c` 编译和 `wpa_supplicant` 链接通过；打包阶段仍因沙箱 fakeroot 权限失败，日志为 `/tmp/pwl_hs_assoc_always_start_compile.log`。
- 提权重跑同一编译目标通过，返回码为 0，日志为 `/tmp/pwl_hs_assoc_always_start_compile_escalated.log`。
- `wpa_supplicant` 已重新生成，二进制时间为 `2026-06-02 17:48:37 +0800`，ipk 时间为 `2026-06-02 18:05:36 +0800`。

### 下一步

- 烧录/安装新的 `wpa-supplicant` 后，STA 侧应在 `Associated with ...` 后看到 `PW_HS gate: assoc success forces PWL handshake ...`、`PW_HS: assoc success hit forced handshake gate ...`、`PW_HS: Starting PWL three-way handshake` 和 MSG1 发送日志。
- 如果仍没有 MSG1，下一步直接看 `pw_hs_start()` 内 `PW_HS: Failed to get BSSID` 或 `PW_HS L2: failed to open dedicated 0x88b4 socket` 等失败日志。

## 2026-06-02 STA 关联成功后 PWL gate 修正

### 做了什么

- 针对现场现象“STA 端进不了握手流程，到 `status=0` 就结束”，定位到 `EVENT_ASSOC` 成功分支：open system 关联后只有 `wpas_pw_hs_pwl_aead_present()` 返回 1 才进入 `pw_hs_start()`，否则立即走默认 `WPA_COMPLETED`。
- 修正 PWL gate 不再只依赖 `wpa_s->current_bss`，而是按 driver 当前关联 BSSID 主动调用 `wpa_supplicant_update_current_bss()` 解析 BSS；必要时才回退到匹配 BSSID 的 `current_bss`。
- PWL vendor IE 检测先查 Beacon IE，失败后再查通用 BSS IE，兼容扫描缓存来自 Probe Response 的情况，并在日志里记录 IE 来源、长度和每个 TLV 的 tag/len。
- 在 open-system 关联成功分支增加关键状态日志：`key_mgmt`、driver BSSID、缓存 BSSID、pending BSSID、`current_bss` 指针；如果未找到 PWL_AEAD，会明确打印继续默认完成路径。
- 保持原有 open/WPA_NONE 限制，不扩大到 WPA/SAE/FT 等其它认证路径。

### 修改文件

- `build_dir/target-aarch64_generic_musl/hostapd-supplicant-full-internal/hostapd-2023-06-22-599d00be/wpa_supplicant/events.c`
- `doc/log.md`

### 备份目录

- `../wxtcode_backup/pwl_hs_20260602_162131_assoc_status_gate/prechange_files.tar.gz`

### 编译/测试

- 沙箱内执行 `make package/network/services/hostapd/compile V=s -j$(nproc)`，`events.c` 编译、`wpa_supplicant` 链接通过；打包阶段仍因沙箱 fakeroot 权限失败，日志为 `/tmp/pwl_hs_assoc_status_gate_compile.log`。
- 提权重跑同一编译目标通过，返回码为 0，日志为 `/tmp/pwl_hs_assoc_status_gate_compile_escalated.log`。
- `wpa_supplicant` 已重新生成，二进制时间为 `2026-06-02 16:29:09 +0800`，ipk 时间为 `2026-06-02 16:33:54 +0800`。

### 下一步

- 烧录/安装新的 `wpa-supplicant` 后，STA 侧先看 `PW_HS gate: open assoc success ...`；如果 PWL_AEAD 被识别，应继续出现 `PW_HS: open system hit PWL handshake gate`、`PW_HS L2: opened dedicated 0x88b4 socket` 和 MSG1 发送日志。
- 如果仍未进入握手，重点看 `PW_HS gate: PWL vendor IE missing...` 或 `PW_HS gate: no PWL_AEAD...` 的 `ie_len/beacon_ie_len/source`，再决定是否需要把 SME 阶段已保护 Auth/Assoc 的结果作为显式状态传到 assoc success gate。

## 2026-06-02 STA 独立 0x88B4 socket 发送握手帧

### 做了什么

- 承接 2026-06-01 日志，确认 open system 关联后已经会进入 `pw_hs_start()`，但 STA 握手发送仍依赖 `wpa_s->l2`，该 socket 是 EAPOL 路径，不能稳定承载 `0x88B4` PWL 握手。
- 按设计文档要求补做本轮备份；本轮开始时 `wpa_supplicant_i.h` 曾先落入 `pw_l2` 字段，已把当前状态纳入备份并在本日志记录。
- 在 `struct wpa_supplicant` 中增加 `pw_l2`，STA 启动握手前用 `l2_packet_init(..., PW_ETHERTYPE, ..., l2_hdr=0)` 打开专用 `0x88B4` socket。
- 将 MSG1 和 MSG3 统一改为 `pw_l2/l2_packet_send(..., PW_ETHERTYPE, payload)`，不再手工拼 LLC/SNAP，也不再走 EAPOL socket。
- STA RX 入口增加可选 Ethernet/LLC/SNAP 剥头，兼容不同二层收包形态后再解析 PWL payload。
- 修正 STA 侧 MIC 校验口径：先解密 `CipherBody` 得到明文，再按 `PC..OUI_TYPE + PlainBody` 计算 MIC，和发送端、AP 侧调试解析口径一致。
- 修正超时重试时 `pw_hs_retry_count` 被 `pw_hs_start()` 清零的问题，避免现场调试时无限重试。
- 在握手完成、失败和 `wpa_supplicant` 清理路径释放 `pw_l2`。

### 修改文件

- `build_dir/target-aarch64_generic_musl/hostapd-supplicant-full-internal/hostapd-2023-06-22-599d00be/wpa_supplicant/wpa_supplicant_i.h`
- `build_dir/target-aarch64_generic_musl/hostapd-supplicant-full-internal/hostapd-2023-06-22-599d00be/wpa_supplicant/pw_three_way_handshake.c`
- `build_dir/target-aarch64_generic_musl/hostapd-supplicant-full-internal/hostapd-2023-06-22-599d00be/wpa_supplicant/wpa_supplicant.c`
- `doc/log.md`

### 备份目录

- `../wxtcode_backup/pwl_hs_20260602_141944_sta_pw_l2_resume/prechange_files.tar.gz`

### 编译/测试

- 沙箱内执行 `make package/network/services/hostapd/compile V=s -j$(nproc)`，`wpa_supplicant.c`、`pw_three_way_handshake.c` 编译和 `wpa_supplicant` 链接通过，日志为 `/tmp/pwl_hs_sta_pw_l2_compile.log`。
- 沙箱内打包阶段因 fakeroot 权限失败：`fakeroot daemon: socket (Operation not permitted)`。
- 提权重跑同一编译命令通过，返回码为 0，日志为 `/tmp/pwl_hs_sta_pw_l2_compile_escalated.log`。
- `wpa_supplicant` 已重新生成，二进制时间为 `2026-06-02 15:35:03 +0800`，ipk 时间为 `2026-06-02 15:38:54 +0800`。

### 下一步

- 烧录新的 `wpa-supplicant` 后，STA 侧观察 `PW_HS L2: opened dedicated 0x88b4 socket`、`PW_HS TX frame: msg=MSG1 ... path=pw_l2/l2_packet_send` 和 `PW_HS TX result: msg=MSG1 ret=...`。
- AP 侧观察 `PWL_HS_AP[...]` 是否收到 MSG1；当前 AP 侧仍只是日志确认 `MSG1 reached AP dispatcher; MSG2 generation hook should run here`，后续需要补 AP 生成 MSG2 才能推动 STA 发送 MSG3。

## 2026-05-26 阶段 0/阶段 1 部分开发回顾

### 做了什么

- 完成阶段 0 的部分基线定位，确认当前有效源码主要在 `build_dir/target-aarch64_generic_musl/.../hostapd-2023-06-22-599d00be/` 下。
- 备份阶段 0 发现的入口文件，并记录 `wpa_supplicant`、`hostapd` 和 `package/network/services/hostapd/Makefile` 等相关文件。
- 在设计文档中补充阶段 0 关键风险，包括 `wapi_rx_receive()` 仍只是打印、STA 缺少独立 `PW_ETHERTYPE` 接收 socket、MSG3 仍走 MLME、MIC 口径不一致等。
- 阶段 1 只完成了部分调试日志增强：AP WAPI/PWL RX 摘要日志、STA 握手 TX/RX 摘要日志，并把完整帧/密文/MIC/明文 dump 降级到 `MSG_MSGDUMP`。
- 明确当前阶段一尚未真正打通 `0x88B4` 明文三次握手；AP 状态机、STA 独立 `pw_l2` RX socket、MSG3 改为 `l2_packet_send()` 仍待实现。

### 修改文件

- `doc/docs/wapi_three_way_handshake_design.md`
- `build_dir/target-aarch64_generic_musl/hostapd-full-internal/hostapd-2023-06-22-599d00be/src/ap/hostapd.c`
- `build_dir/target-aarch64_generic_musl/hostapd-supplicant-full-internal/hostapd-2023-06-22-599d00be/wpa_supplicant/pw_three_way_handshake.c`

### 备份目录

- `../wxtcode_backup/pwl_hs_20260526_171118_stage0/`
- `../wxtcode_backup/pwl_hs_20260526_174833_doc_debug_logs/`

### 编译/测试

- 执行过 `make package/network/services/hostapd/compile V=s -j$(nproc)`。
- 沙箱内运行在 fakeroot packaging 阶段失败，日志为 `/tmp/pwl_hs_doc_debug_compile.log`。
- 提权重跑通过，返回码为 0，日志为 `/tmp/pwl_hs_doc_debug_compile_escalated.log`。

### 下一步

- 继续阶段 1：先补 STA 侧独立 `PW_ETHERTYPE`/`0x88B4` 接收 socket。
- 将 STA MSG3 从 `wpa_drv_send_mlme()` 改为 `l2_packet_send(..., PW_ETHERTYPE, ...)`。
- 将 AP `wapi_rx_receive()` 从日志入口改造成明文状态机分发入口。
- 在 open system 关联路径上拦截默认 `WPA_COMPLETED`，只在 PWL_AEAD BSS 上启动三次握手。

## 2026-05-27 文档要求补充

### 做了什么

- 查找并确认昨日备份目录、变更记录和阶段 1 部分开发内容。
- 在设计文档中补充 open system 要求：802.11 Authentication 必须走 open system 路径，PWL_AEAD/custom-auth 只是在 open system 的 Auth/Assoc 帧上追加 trigger 并保护，不覆盖 Shared Key、SAE、FT 等其它认证算法。
- 在设计文档中补充开发日志要求：每次开发修改结束后必须更新 `doc/log.md`，记录做了什么、改了哪些文件、备份目录、编译/测试结果和下一步计划。
- 新建本日志文件，用于后续开发持续记录。

### 修改文件

- `doc/docs/wapi_three_way_handshake_design.md`
- `doc/log.md`

### 备份目录

- `../wxtcode_backup/pwl_hs_20260527_151124_doc_log/`

### 编译/测试

- 本轮只改文档，未执行编译。
- 已执行文档内容核对和 git 状态检查。

### 下一步

- 后续每轮代码开发前先列出待改文件并备份。
- 开发完成后继续更新 `doc/log.md`。
- 优先推进阶段 1 剩余内容：STA `pw_l2` RX socket、MSG3 二层发送、AP 明文分发入口、open system 路径下的完成状态拦截。

## 2026-05-27 open system 用语统一和编译验证

### 做了什么

- 检查设计文档和开发日志中新增要求的写法，发现存在 `Open System/OpenSystem`、`Open System`、`OpenSystem` 等不统一写法。
- 按要求统一为小写 `open system`。
- 保留代码/配置字面量写法：`auth_alg=OPEN` 和 `OPEN_SYSTEM` 未改动，因为它们是配置值或代码枚举语义。
- 执行 hostapd 包编译验证。

### 修改文件

- `doc/docs/wapi_three_way_handshake_design.md`
- `doc/log.md`

### 备份目录

- `../wxtcode_backup/pwl_hs_20260527_154706_open_system_compile/`

### 编译/测试

- 执行 `make package/network/services/hostapd/compile V=s -j$(nproc)`。
- 编译返回码为 0，日志为 `/tmp/pwl_hs_open_system_compile.log`。
- 日志尾部显示 `hostapd/full-internal/compile` 和 `hostapd/supplicant-full-internal/compile` 均完成。

### 下一步

- 继续阶段 1 剩余内容：STA `pw_l2` RX socket、MSG3 二层发送、AP 明文分发入口、open system 路径下的完成状态拦截。

## 2026-05-27 WPA 扫描非目标 OUI 日志过滤

### 做了什么

- 根据现场日志确认周围 Beacon/ProbeResp 中存在多个非 PWL Vendor IE，导致 `wpa_supplicant` 反复打印 `Vendor IE OUI不匹配` 和 `调用decrypt_pwl_sm失败`。
- 未修改 PWL Vendor IE 解析判断逻辑，仍只接受当前测试目标 OUI/type `00:ee:ff:fe`。
- 将完整 IE hexdump 从 `MSG_INFO` 降为 `MSG_MSGDUMP`。
- 将非目标 Vendor IE OUI、长度不足 Vendor IE、未找到 PWL Vendor IE 的提示从 `MSG_INFO` 降为 `MSG_DEBUG`，减少周围杂散信号造成的 INFO 日志噪声。

### 修改文件

- `build_dir/target-aarch64_generic_musl/hostapd-supplicant-full-internal/hostapd-2023-06-22-599d00be/wpa_supplicant/bss.c`
- `doc/log.md`

### 备份目录

- `../wxtcode_backup/pwl_hs_20260527_172022_filter_wpa_oui_logs/`

### 编译/测试

- 已完成代码级核对，确认 `找到自定义OUI AP` 的 INFO 日志保留。
- 沙箱内执行 `make package/network/services/hostapd/compile V=s -j$(nproc)` 在 fakeroot 打包阶段失败，日志为 `/tmp/pwl_hs_filter_wpa_oui_logs_compile.log`。
- 提权重跑同一编译命令通过，返回码为 0，日志为 `/tmp/pwl_hs_filter_wpa_oui_logs_compile_escalated.log`。
- `wpa_supplicant` 已重新生成，二进制时间为 `2026-05-27 17:33:07 +0800`，ipk 时间为 `2026-05-27 17:42:45 +0800`。

### 下一步

- 编译 `package/network/services/hostapd`，确认 `wpa_supplicant` 重新生成。
- 烧录后用 `logread -f | grep -E 'PWL|CUSTOM_AUTH|自定义OUI|decrypt_pwl|Vendor IE'` 观察是否只保留目标 PWL 相关 INFO 日志。

# 2026-06-01 open system 触发握手并增强 AP 收包日志

### 做了什么

- 在 `wpa_supplicant/events.c` 里补了 PWL_AEAD 判定，open system 关联完成后不再直接进 `WPA_COMPLETED`，而是先进入 `pw_hs_start()`。
- 在 `wpa_supplicant/pw_three_way_handshake.c` 里把 MSG3 发送从 `wpa_drv_send_mlme()` 改成 `l2_packet_send(..., PW_ETHERTYPE, ...)`，这样三次握手能真正走进 PWL 发送路径。
- 在 `hostapd/src/ap/hostapd.c` 里把 `wapi_rx_receive()` 改成了明显的 AP 接收日志入口，收到 0x88B4 后会打印醒目的 `PWL_HS_AP` 前缀，并尝试按固定测试 key 解密、验 MIC 和分类 MSG1/MSG3。
- 在 `wpa_supplicant/Makefile` 里补进了 `pw_three_way_handshake.o`，否则 `events.c` 调用 `pw_hs_start()` 会在链接阶段失败。

### 修改文件

- `build_dir/target-aarch64_generic_musl/hostapd-supplicant-full-internal/hostapd-2023-06-22-599d00be/wpa_supplicant/events.c`
- `build_dir/target-aarch64_generic_musl/hostapd-supplicant-full-internal/hostapd-2023-06-22-599d00be/wpa_supplicant/pw_three_way_handshake.c`
- `build_dir/target-aarch64_generic_musl/hostapd-supplicant-full-internal/hostapd-2023-06-22-599d00be/wpa_supplicant/Makefile`
- `build_dir/target-aarch64_generic_musl/hostapd-full-internal/hostapd-2023-06-22-599d00be/src/ap/hostapd.c`
- `doc/log.md`

### 备份目录

- `codex_backups/pwl_hs_20260601_open_system_ap_rx/prechange.tar.gz`
- `codex_backups/pwl_hs_20260601_open_system_ap_rx/wpa_supplicant_Makefile.prechange`

### 编译/测试

- 沙箱内执行 `make package/network/services/hostapd/compile V=s -j$(nproc)`，源码阶段通过，但 fakeroot 打包阶段失败，日志为 `/tmp/pwl_hs_open_system_ap_rx_compile.log`。
- 提权重跑同一编译命令通过，返回码为 0，日志为 `/tmp/pwl_hs_open_system_ap_rx_compile_escalated.log`。
- 中途先暴露出 `undefined reference to pw_hs_start`，补上 `wpa_supplicant/Makefile` 中的 `pw_three_way_handshake.o` 以后通过。

### 下一步

- 烧录后在 STA 侧看 `PW_HS: open system hit PWL handshake gate`、`PW_HS TX frame: msg=MSG1`、`path=l2_packet_send`。
- AP 侧看 `PWL_HS_AP[...]` 开头的显眼日志，确认 MSG1 进到了接收分发器。

## 2026-05-27 AP key 安装失败不阻断 Beacon

### 做了什么

- 根据现场 `failed to install AP key for interface wlan0`、`TLV decoding failed` 和 STA 扫不到 AP 的现象，定位到 `get_beacon_security_fields()` 在 AP 管理帧保护 key 下发失败时返回 `-1`。
- 该返回值会被 Beacon 构建路径当成 TLV 解码失败处理，并直接返回失败，导致 AP 不继续生成 Beacon。
- 未修改 TLV 解析逻辑，也未修改 STA 解析逻辑。
- 将 AP key 下发失败改为固定测试阶段的非致命错误：保留错误日志，但继续使用已生成的 PWL Beacon 安全参数生成 Beacon。

### 修改文件

- `build_dir/target-aarch64_generic_musl/hostapd-full-internal/hostapd-2023-06-22-599d00be/src/ap/pwl_key_lib.c`
- `doc/log.md`

### 备份目录

- `../wxtcode_backup/pwl_hs_20260527_181119_ap_key_nonfatal/`

### 编译/测试

- 沙箱内执行 `make package/network/services/hostapd/compile V=s -j$(nproc)` 在 fakeroot 打包阶段失败，日志为 `/tmp/pwl_hs_ap_key_nonfatal_compile.log`。
- 提权重跑同一编译命令通过，返回码为 0，日志为 `/tmp/pwl_hs_ap_key_nonfatal_compile_escalated.log`。
- `hostapd` 已重新生成，二进制时间为 `2026-05-27 18:31:51 +0800`，ipk 时间为 `2026-05-27 18:32:59 +0800`。

### 下一步

- 烧录新的 `hostapd` 后确认 AP 能被 STA 扫到。
- AP 日志中如果仍出现 `failed to install AP key`，说明驱动/vendor cmd key 下发仍未成功，但不应再导致 AP 消失。
- 后续需要继续确认 AP 侧 custom-auth key 下发接口和真实 UKey/PWL key 来源。

## 2026-05-27 回滚到最新 PWL/hostapd 修改

### 做了什么

- 根据本日志和 `doc/docs/wapi_three_way_handshake_design.md` 核对当前 `CONFIG_TARGET_ARCH_PACKAGES="aarch64_generic"`，确认有效源码树为 `build_dir/target-aarch64_generic_musl/...`。
- 确认 `wpa_supplicant/bss.c` 的非目标 OUI 日志过滤和 `pw_three_way_handshake.c` 的阶段 1 调试日志仍在。
- 恢复 `hostapd.c` 中 AP 侧 `wapi_rx_receive()` 的 WAPI/PWL RX 摘要日志，并把完整帧 dump 保持在 `MSG_MSGDUMP`。
- 恢复 `pwl_key_lib.c` 中 AP custom-auth key 下发失败的非致命处理：保留错误日志，但继续使用已生成的 PWL Beacon 安全参数。

### 修改文件

- `build_dir/target-aarch64_generic_musl/hostapd-full-internal/hostapd-2023-06-22-599d00be/src/ap/hostapd.c`
- `build_dir/target-aarch64_generic_musl/hostapd-full-internal/hostapd-2023-06-22-599d00be/src/ap/pwl_key_lib.c`
- `doc/log.md`

### 备份目录

- `/tmp/pwl_hs_rollback_latest_prechange_20260527_213240.tar.gz`

### 编译/测试

- 沙箱内执行 `make package/network/services/hostapd/compile V=s -j$(nproc)`，源码编译通过，但 fakeroot 打包阶段因沙箱权限失败，日志为 `/tmp/pwl_hs_rollback_latest_compile.log`。
- 提权重跑同一编译命令通过，返回码为 0，日志为 `/tmp/pwl_hs_rollback_latest_compile_escalated.log`。
- `hostapd` 已重新生成，二进制时间为 `2026-05-27 21:37:11 +0800`，ipk 时间为 `2026-05-27 21:38:34 +0800`。

### 下一步

- 烧录后确认 AP 能被 STA 扫到。
- AP 侧观察 `WAPI RX summary`、`WAPI RX PWL IE` 和 `CUSTOM_AUTH: failed to install AP key ... continuing` 日志。
- STA 侧继续用 `logread -f | grep -E 'PWL|CUSTOM_AUTH|自定义OUI|decrypt_pwl|Vendor IE'` 确认非目标 OUI 噪声仍被压到 DEBUG。

## 2026-05-27 STA 扫描 Beacon 日志

### 做了什么

- 在 `wpa_supplicant` 更新扫描结果时增加一条 Beacon 扫描日志。
- 日志只在驱动扫描结果携带 `beacon_ie_len` 时打印，内容包含 BSSID、频点、信号和 Beacon IE 长度。
- 日志位置在 PWL Vendor IE 解析前，非目标 PWL IE 被过滤时仍能看到 Beacon 扫描提示。

### 修改文件

- `build_dir/target-aarch64_generic_musl/hostapd-supplicant-full-internal/hostapd-2023-06-22-599d00be/wpa_supplicant/bss.c`
- `doc/log.md`

### 编译/测试

- 沙箱内执行 `make package/network/services/hostapd/compile V=s -j$(nproc)`，源码编译通过，但 fakeroot 打包阶段因沙箱权限失败，日志为 `/tmp/pwl_hs_scan_beacon_log_compile.log`。
- 提权重跑同一编译命令通过，返回码为 0，日志为 `/tmp/pwl_hs_scan_beacon_log_compile_escalated.log`。
- `wpa_supplicant` 已重新生成，二进制时间为 `2026-05-27 21:46:52 +0800`，ipk 时间为 `2026-05-27 21:48:31 +0800`。

## 2026-06-24 squashfs 镜像合入 rkcrypto 用户态底座

### 做了什么

- 目标镜像改为 `bin/targets/rockchip/armv8/openwrt-rockchip-armv8-lyt_t68m-squashfs-sysupgrade.img`，未改动原始镜像。
- 从 `doc/openwrt-rockchip-armv8-lyt_t68m-ext4-sysupgrade.img.gz` 的 rootfs 中提取 `rkcrypto` 用户态组件。
- 目标 squashfs 镜像自身内核 ABI 为 `6.12.38-1-05010e51be2eb9670e3a324b374fdb95`，且已经包含匹配的 `cryptodev.ko`、`crypto_user.ko`、`/etc/modules.d/50-cryptodev` 和 `/etc/modules.d/09-crypto-user`。
- 未把上传 ext4 镜像中的 `6.12.93` 内核模块复制进目标 squashfs，避免跨 ABI 混用 kmod。
- 合入文件包括：
  - `/usr/lib/librkcrypto.so`
  - `/usr/bin/librkcrypto_test`
  - `/usr/include/rk_cryptodev.h`
  - `/usr/include/cryptodev.h`
  - `/usr/include/rkcrypto_*.h`
  - `/usr/include/rk_list.h`
  - `/usr/include/dma-heap.h`
  - `/usr/lib/opkg/info/rkcrypto.control`
  - `/usr/lib/opkg/info/rkcrypto.list`
  - `/usr/lib/opkg/info/rkcrypto.prerm`
- 在目标 rootfs 的 `/usr/lib/opkg/status` 中补入 `Package: rkcrypto` 状态段。
- 重打包 squashfs 时使用 xz、256K block、无 xattrs、`root/root` 所有者，并补回 `/dev/console` 设备节点。

### 输出文件

- `bin/targets/rockchip/armv8/openwrt-rockchip-armv8-lyt_t68m-squashfs-sysupgrade-rkcrypto.img`
- `bin/targets/rockchip/armv8/openwrt-rockchip-armv8-lyt_t68m-squashfs-sysupgrade-rkcrypto.img.gz`

### 校验

- 从新镜像重新切出 rootfs 分区后，`unsquashfs -s` 确认仍为 Squashfs 4.0、xz 压缩、block size `262144`、无 xattrs。
- `unsquashfs -ll` 确认存在：
  - `/dev/console`
  - `/usr/lib/librkcrypto.so`
  - `/usr/bin/librkcrypto_test`
  - `/usr/lib/opkg/info/rkcrypto.control`
  - `/usr/lib/opkg/info/rkcrypto.list`
  - `/usr/lib/opkg/info/rkcrypto.prerm`
- `unsquashfs -cat ... usr/lib/opkg/status` 确认存在 `Package: rkcrypto`。
- `gzip -t` 校验新的 `.img.gz` 通过。
- SHA256:
  - `301c7fafde1c1d336a72933b20e3c4c624d1b81dd0b89eb246648d6b0c05a5d7  openwrt-rockchip-armv8-lyt_t68m-squashfs-sysupgrade-rkcrypto.img`
  - `7f8fe4fda365ea790d5678a541b734c25d1ae667402d607ef3673b2d8a15ffa7  openwrt-rockchip-armv8-lyt_t68m-squashfs-sysupgrade-rkcrypto.img.gz`

## 2026-06-24 squashfs 镜像合入 RK3568 硬件 crypto BSP 模块

### 背景

- 板端执行 `cat /proc/crypto | grep 'sm4'` 只看到 `driver : sm4-generic`。
- `librkcrypto_test -throughput` 在创建 cryptodev session 时出现 `CIOCGSESSION error 22`。
- 结论是上一版镜像只合入了 `rkcrypto` 用户态库，目标 rootfs 中缺少同 ABI 的 RK3568 硬件 crypto 内核模块。

### 做了什么

- 继续基于 squashfs 目标镜像处理，未覆盖原始镜像。
- 确认 boot 分区中的 `rockchip.dtb` 已包含 `crypto@fe380000`：
  - `compatible = "rockchip,rk3568-crypto"`
  - `status = "okay"`
- 合入同 ABI 模块：
  - `/lib/modules/6.12.38/rk3568_crypto_bsp.ko`
- 增加自动加载配置：
  - `/etc/modules.d/49-rk3568-crypto-bsp`
- 补入 opkg 元数据：
  - `/usr/lib/opkg/info/kmod-rk3568-crypto-bsp.control`
  - `/usr/lib/opkg/info/kmod-rk3568-crypto-bsp.list`
  - `/usr/lib/opkg/info/kmod-rk3568-crypto-bsp.postinst`
  - `/usr/lib/opkg/info/kmod-rk3568-crypto-bsp.prerm`
  - `/usr/lib/opkg/status` 中 `Package: kmod-rk3568-crypto-bsp`
- `modinfo` 确认模块 vermagic 为 `6.12.38 SMP mod_unload aarch64`，匹配目标 squashfs kernel ABI。
- 自动加载序号放在 `50-cryptodev` 前，确保硬件算法先注册，再提供 `/dev/crypto` 用户态接口。

### 输出文件

- `bin/targets/rockchip/armv8/openwrt-rockchip-armv8-lyt_t68m-squashfs-sysupgrade-rkcrypto-hw.img`
- `bin/targets/rockchip/armv8/openwrt-rockchip-armv8-lyt_t68m-squashfs-sysupgrade-rkcrypto-hw.img.gz`

### 校验

- 从新镜像重新切出 rootfs 分区后，`unsquashfs -s` 确认仍为 Squashfs 4.0、xz 压缩、block size `262144`、无 xattrs。
- `unsquashfs -ll` 确认存在：
  - `/dev/console`
  - `/etc/modules.d/49-rk3568-crypto-bsp`
  - `/lib/modules/6.12.38/rk3568_crypto_bsp.ko`
  - `/usr/lib/librkcrypto.so`
  - `/usr/bin/librkcrypto_test`
  - `/usr/lib/opkg/info/kmod-rk3568-crypto-bsp.*`
- `unsquashfs -cat ... usr/lib/opkg/status` 确认存在 `Package: rkcrypto` 和 `Package: kmod-rk3568-crypto-bsp`。
- 新镜像 boot 分区反解 `rockchip.dtb`，确认 `crypto@fe380000` 仍为 `status = "okay"`。
- `gzip -t` 校验新的 `.img.gz` 通过。
- SHA256:
  - `8bcc38e65cd9410d918cc69e4f1db72f2c050e3a652f85498eb64b5eb0d88444  openwrt-rockchip-armv8-lyt_t68m-squashfs-sysupgrade-rkcrypto-hw.img`
  - `0bdda3e129f87d21110f64a0d53d4802e5937d07411397d0c32b243c2798c654  openwrt-rockchip-armv8-lyt_t68m-squashfs-sysupgrade-rkcrypto-hw.img.gz`

### 板端验证重点

- `lsmod | grep rk3568_crypto_bsp` 应能看到模块已加载。
- `dmesg | grep -Ei 'rkcrypto|rk-crypto|CRYPTO V2|Accelerator|crypto@fe380000'` 应能看到硬件 crypto 注册日志。
- `/proc/crypto` 中 SM4 算法应出现 `ecb-sm4-rk`、`cbc-sm4-rk` 等 driver 名，而不是只有 `sm4-generic`。
- `librkcrypto_test -throughput` 的完整 DES/RSA 项可能仍受内核传统算法/RSA 配置影响；数据帧硬件加密重点先验证 SM4 后端注册和 SM4 加解密路径。

## 2026-06-24 补充 SM4 专用 librkcrypto 测速工具

### 背景

- 板端 `librkcrypto_test -throughput` 会先跑 DES/RSA，当前 BSP 未覆盖这些完整测试项时会出现失败日志。
- 数据帧硬件加密验证只需要确认 SM4 cipher 路径能创建 session、能加解密、并且 `/proc/rkcrypto` 硬件计数增长。

### 做了什么

- 新增源码：
  - `doc/crypto/rkcrypto-1.0.0/test/librkcrypto_sm4_speed.c`
  - `doc/crypto/rkcrypto-1.0.0/test/librkcrypto_sm4_speed_mem_stub.c`
- 工具只测试 SM4 cipher，不触发 DES/RSA。
- 支持模式：
  - `ecb`
  - `cbc`
  - `cfb`
  - `ofb`
  - `ctr`
  - `all`
- 输出内容包括：
  - `/proc/crypto` 中对应算法 driver 名，例如 `cbc-sm4-rk`
  - block size、rounds、耗时、MiB/s
  - `/proc/rkcrypto` 的 `complete_cnt`、`irq_cnt`、`error_cnt` 增量
- 交叉编译输出：
  - `bin/targets/rockchip/armv8/librkcrypto_sm4_speed`
- 已把工具合入新的 squashfs 镜像：
  - `/usr/bin/librkcrypto_sm4_speed`

### 输出文件

- `bin/targets/rockchip/armv8/librkcrypto_sm4_speed`
- `bin/targets/rockchip/armv8/openwrt-rockchip-armv8-lyt_t68m-squashfs-sysupgrade-rkcrypto-hw-sm4speed.img`
- `bin/targets/rockchip/armv8/openwrt-rockchip-armv8-lyt_t68m-squashfs-sysupgrade-rkcrypto-hw-sm4speed.img.gz`

### 校验

- `file bin/targets/rockchip/armv8/librkcrypto_sm4_speed` 确认为 AArch64 musl 可执行文件，已 strip。
- `readelf -d` 确认运行时只依赖：
  - `libgcc_s.so.1`
  - `libc.so`
- 从新镜像重新切出 rootfs 分区后，`unsquashfs -ll` 确认存在：
  - `/usr/bin/librkcrypto_sm4_speed`
  - `/usr/bin/librkcrypto_test`
  - `/usr/lib/librkcrypto.so`
  - `/lib/modules/6.12.38/rk3568_crypto_bsp.ko`
  - `/etc/modules.d/49-rk3568-crypto-bsp`
- `gzip -t` 校验新的 `.img.gz` 通过。
- SHA256:
  - `2c6421460e1942b2a994ab806f4da83905da86f4afd11f38189d26a74f420edc  librkcrypto_sm4_speed`
  - `41ef2ff676019d987a528e47f836e670448c4ce6948aafc140037bab302a2d08  openwrt-rockchip-armv8-lyt_t68m-squashfs-sysupgrade-rkcrypto-hw-sm4speed.img`
  - `b68fd0c79ec3ed7b53593c650a090ecd56dba9603ca6b45229624ac0e91ad530  openwrt-rockchip-armv8-lyt_t68m-squashfs-sysupgrade-rkcrypto-hw-sm4speed.img.gz`

### 板端命令

```sh
cat /proc/crypto | grep -A1 'sm4'
cat /proc/rkcrypto
librkcrypto_sm4_speed -m cbc -s 5 -b 1048576
librkcrypto_sm4_speed -m ctr -s 5 -b 1048576
librkcrypto_sm4_speed -m all -s 3 -b 1048576
cat /proc/rkcrypto
```

### 判断标准

- 输出中的 `driver=` 应为 `*-sm4-rk`，例如 `cbc-sm4-rk`、`ctr-sm4-rk`。
- `rk_complete_delta` 或 `rk_irq_delta` 应大于 0，表示请求进入 RK crypto 硬件路径。
- `rk_error_delta` 应为 0。

## 2026-06-24 SM4 speed 增加 AF_ALG fallback

### 背景

- 板端执行 `librkcrypto_sm4_speed -m cbc -s 5 -b 1048576` 时，`/proc/crypto` 已显示 `driver=cbc-sm4-rk`，但 `librkcrypto` 创建 `/dev/crypto` session 失败：
  - `CIOCGSESSION error 22`
  - `init failed: 0xf0000001`
- 结论：
  - RK SM4 硬件算法已注册。
  - 失败点在 `librkcrypto -> /dev/crypto -> cryptodev` 这一层，不在 SM4 硬件算法注册。
  - 无需重烧录即可先通过 Linux AF_ALG 入口验证 `cbc(sm4)`、`ctr(sm4)` 等 skcipher 硬件路径。

### 做了什么

- 更新 `doc/crypto/rkcrypto-1.0.0/test/librkcrypto_sm4_speed.c`：
  - 新增 `-B auto|librkcrypto|afalg`
  - 默认 `-B auto`
  - `auto` 会先尝试 `librkcrypto`，如果 `CIOCGSESSION` 失败则自动 fallback 到 AF_ALG
  - `-B afalg` 可直接跳过 `/dev/crypto`，直接使用 `AF_ALG + skcipher + cbc(sm4)/ctr(sm4)`
- 重新编译输出：
  - `bin/targets/rockchip/armv8/librkcrypto_sm4_speed`
- 生成不重烧录热更新包：
  - `bin/targets/rockchip/armv8/sm4_speed_hotfix_aarch64_generic_6.12.38.tar.gz`

### 热更新包内容

- `librkcrypto_sm4_speed`
- `modules/af_alg.ko`
- `modules/algif_skcipher.ko`
- `modules/crypto_user.ko`

### SHA256

- `9d76b3528ac270ad3e3eb07482198b1ea8584bc7a1ef84690c707c2d70e62326  librkcrypto_sm4_speed`
- `c9e38bba084d68b821bd3341dec4ae9d6e71e248746dc8acae42c5b0a8044fd7  sm4_speed_hotfix_aarch64_generic_6.12.38.tar.gz`

### 板端建议命令

```sh
librkcrypto_sm4_speed -B afalg -m cbc -s 5 -b 1048576
librkcrypto_sm4_speed -B afalg -m ctr -s 5 -b 1048576
librkcrypto_sm4_speed -B afalg -m all -s 3 -b 1048576
```

### 注意

- `-b` 必须是 16 字节倍数；`104857` 不是 16 的倍数，应使用 `1048576`。
- 如果 AF_ALG 报 `Address family not supported` 或 `Protocol not supported`，需要加载 `af_alg.ko` 和 `algif_skcipher.ko`。

## 2026-06-24 合入 Rockchip BSP cryptodev_linux 第二部分

### 背景

- 之前只合入了 RK3568 crypto engine driver，`/proc/crypto` 能看到 `cbc-sm4-rk`、`ctr-sm4-rk` 等硬件算法。
- 但 `librkcrypto` 仍通过 `/dev/crypto` 进入 OpenWrt 原版 `cryptodev.ko`，该层不认识 Rockchip 扩展算法编号，所以 `CIOCGSESSION` 返回 `EINVAL`：
  - `E rkcrypto: [rk_create_session, 311]: CIOCGSESSION error 22!`
- `doc/code/rockchip/cryptodev_linux/rk_cryptodev.c` 里才有 Rockchip BSP 的算法映射：
  - `CRYPTO_RK_SM4_CBC -> cbc-sm4-rk`
  - `CRYPTO_RK_SM4_CTR -> ctr-sm4-rk`
  - 其他 SM4 模式同理。

### 做了什么

- 修改 `package/kernel/rk3568-crypto-bsp`，把 `cryptodev_linux/cryptodev.ko` 合入同一个 kernel package。
- `kmod-rk3568-crypto-bsp` 现在包含：
  - `cryptodev.ko`
  - `rk3568_crypto_bsp.ko`
- 新增 include wrapper：
  - `package/kernel/rk3568-crypto-bsp/src/include/uapi/linux/cryptodev.h`
  - `package/kernel/rk3568-crypto-bsp/src/include/uapi/linux/rk_cryptodev.h`
- 外部模块编译时增加：
  - `CONFIG_CRYPTO_DEV_ROCKCHIP_DEV=m`
  - `CONFIG_CRYPTO_DEV_ROCKCHIP_DEV_MODULE=1`
- 为避免当前内核缺少 akcipher 导出导致 `modpost` 失败，暂时关闭 Rockchip BSP cryptodev 中 RSA/ECC ioctl 路径；SM4/symmetric 路径保留。

### 编译验证

命令：

```sh
make package/kernel/rk3568-crypto-bsp/compile V=s -j$(nproc)
```

结果：

- 编译和 IPK 打包成功。
- 产物：
  - `bin/targets/rockchip/armv8/packages/kmod-rk3568-crypto-bsp_6.12.38-1_aarch64_generic.ipk`
  - `build_dir/target-aarch64_generic_musl/linux-rockchip_armv8/rk3568-crypto-bsp/cryptodev_linux/cryptodev.ko`
  - `build_dir/target-aarch64_generic_musl/linux-rockchip_armv8/rk3568-crypto-bsp/rkcrypto/rk3568_crypto_bsp.ko`
- `modinfo` 确认：
  - `cryptodev.ko` vermagic: `6.12.38 SMP mod_unload aarch64`
  - `rk3568_crypto_bsp.ko` vermagic: `6.12.38 SMP mod_unload aarch64`
- `nm -u cryptodev.ko` 确认不再残留 `crypto_alloc_akcipher` 这类 RSA/ECC 未解析符号。

### 不重烧录热更新包

生成：

- `bin/targets/rockchip/armv8/rkcrypto_cryptodev_hotfix_aarch64_generic_6.12.38.tar.gz`

内容：

- `cryptodev.ko`
- `rk3568_crypto_bsp.ko`
- `librkcrypto_sm4_speed`
- `README.md`

SHA256:

- `fedcd1a9ff28a90a5f05b32fbf3bd7de2c31f2c3798359122c7db634fc8ed9f7  rkcrypto_cryptodev_hotfix_aarch64_generic_6.12.38.tar.gz`
- `88d9b84b47f60eeb8ff3c672e07ea51c9cdbb00b4e8e6286e8f077b4211d52d3  kmod-rk3568-crypto-bsp_6.12.38-1_aarch64_generic.ipk`
- `573c90f49563e98419d38ea1caa502e171d042b9942676f1c3c7dabbea295eec  cryptodev.ko`
- `10fd940d14684dabfec00ac7eeaeaf7ab964a90ade270f9582e0654037d54e70  rk3568_crypto_bsp.ko`
- `9d76b3528ac270ad3e3eb07482198b1ea8584bc7a1ef84690c707c2d70e62326  librkcrypto_sm4_speed`

### 板端验证重点

- 该热更新包只能用于 `aarch64_generic / 6.12.38`，不能用于 `6.12.93`。
- 上板时先卸载原版 `cryptodev`，再加载 Rockchip BSP `cryptodev.ko`，最后加载 `rk3568_crypto_bsp.ko`。
- 验证命令：

```sh
librkcrypto_sm4_speed -B librkcrypto -m cbc -s 5 -b 1048576
librkcrypto_sm4_speed -B librkcrypto -m ctr -s 5 -b 1048576
```

预期：

- 不再出现 `CIOCGSESSION error 22`。
- 输出中的 driver 应为 `cbc-sm4-rk`、`ctr-sm4-rk`。

## 2026-06-25 AP 侧 MSG3 解析与数据密钥安装补全

### 备份

- 修改前备份：`codex_backups/pwl_data_mac80211_day1_ap_msg3_key_20260625/prechange_files.tar.gz`

### 做了什么

- 新增 AP 侧 PWL 三次握手模块：
  - `package/network/services/hostapd/src/src/ap/pwl_hs_ap.c`
  - `package/network/services/hostapd/src/src/ap/pwl_hs_ap.h`
- AP 在 BSS setup 后监听 `0x88b4` PWL 帧，cleanup 时释放 L2 句柄。
- AP 收到 MSG1 后调用 `PWL_GetAPAuthRes`，缓存：
  - `AuthRes`
  - `BNotify`
  - 期望的 `AuthConf`
  - 期望的 `BRes`
  - 单播数据密钥
  - 组播/广播密钥
  - `GPN`
  - `SSID key`
- AP 收到 MSG3 后解析 `AuthConf/BRes`，先比对缓存值，再安装数据帧密钥；只有安装成功才授权 STA。
- AP 数据密钥安装路径与 STA 侧保持一致：
  - 本地上下文：`pwl_data_crypto_install_peer(role=PWL_DATA_ROLE_AP, key_id=0, cipher=0x01)`
  - 内核/mac80211：`hostapd_drv_set_key(..., WPA_ALG_PWL_SM4_OFB_CMAC, ..., KEY_FLAG_RX_TX)`
  - cipher suite：`0x00e0fc01`
  - key material 长度：32 字节
  - PN/RSC 长度：16 字节
- `PWL_GetAPAuthRes` fixed-test stub 补齐到 AP/STA 一致的数据材料，便于两端联调。
- MSG3 校验中，`BNotify/BRes` 允许零长度字段；按“字段存在”判断，不按“长度非零”判断。
- 持久补丁：
  - `package/network/services/hostapd/patches/991-pwl-data-rkcrypto-objects.patch`
  - `package/network/services/hostapd/patches/993-pwl-ap-msg3-data-key.patch`

### 不改动范围

- 未修改信标、认证、关联管理帧流程。
- 未修改三次握手前管理帧的软件加密路径。
- 日志未输出原始密钥、完整 PN/RSC 或明文负载。

### 验证

命令：

```sh
git diff --check -- package/network/services/hostapd/patches/991-pwl-data-rkcrypto-objects.patch package/network/services/hostapd/patches/993-pwl-ap-msg3-data-key.patch package/network/services/hostapd/src/src/ap/pwl_hs_ap.c package/network/services/hostapd/src/src/ap/pwl_hs_ap.h package/network/services/hostapd/src/src/common/pwlwkf.h
make package/network/services/hostapd/compile V=s -j$(nproc)
```

结果：

- `git diff --check` 通过。
- OpenWrt 交叉编译阶段通过，`pwl_hs_ap.c` 已编译为 `pwl_hs_ap.o`。
- hostapd 链接阶段通过，链接命令包含：
  - `src/common/pwl_sm4_ofb_cmac.o`
  - `src/common/pwl_data_crypto.o`
  - `src/ap/pwl_hs_ap.o`
- 生成的 hostapd 二进制中可看到：
  - `PWL_HS_AP_MSG3_CHECK`
  - `PWL_DATA_KEY_INSTALL_AP`
  - `PWL_GetAPAuthRes`
- 当前沙箱不允许 `fakeroot` 启动 daemon，IPK 打包阶段失败：
  - `fakeroot daemon: socket (Operation not permitted)`
  - 已尝试申请外部权限继续打包，但权限被拒绝。

## 2026-06-25 AP MSG3 与 STA 数据密钥安装持久化补齐

### 备份

- 修改前备份：`codex_backups/pwl_data_mac80211_day1_sta_persist_20260625/prechange_files.tar.gz`

### 做了什么

- 补齐 STA 侧持久化源码，避免重新 prepare/compile 后丢失旧 build_dir 里的三次握手代码：
  - `package/network/services/hostapd/src/wpa_supplicant/pw_three_way_handshake.c`
  - `package/network/services/hostapd/src/wpa_supplicant/pw_three_way_handshake.h`
  - `package/network/services/hostapd/src/wpa_supplicant/pw_hs_common.h`
  - `package/network/services/hostapd/src/wpa_supplicant/pwl_sta_key.h`
  - `package/network/services/hostapd/src/wpa_supplicant/global_sta_key.h`
  - `package/network/services/hostapd/src/wpa_supplicant/pwlwkf.h`
- STA 在 open-system 关联成功后进入 PWL 三次握手，保持 `WPA_ASSOCIATED`，等 MSG2/MSG3 完成后再 `WPA_COMPLETED`。
- `PWL_GetSTAAuthConf()` fixed-test stub 与 AP 的 `PWL_GetAPAuthRes()` 输出使用同一套数据材料，便于 AP/STA 联调。
- STA 在 MSG3 发送成功后安装数据帧密钥：
  - 本地上下文：`pwl_data_crypto_install_peer(role=PWL_DATA_ROLE_STA, key_id=0, cipher=0x01)`
  - 内核/mac80211：`wpa_drv_set_key(..., WPA_ALG_PWL_SM4_OFB_CMAC, ..., KEY_FLAG_RX_TX)`
  - set_key 失败时清理本地 data context 并 fail closed。
- `991-pwl-data-rkcrypto-objects.patch` 为 wpa_supplicant 补 `CFLAGS += -DCONFIG_CUSTOM_AUTH` 和 `pw_three_way_handshake.o`。
- 新增 `994-pwl-sta-three-way-data-key-hooks.patch`，持久化 STA 的 event hook 和 `struct wpa_supplicant` PWL 状态字段。

### 不改动范围

- 未修改信标、认证、关联管理帧的软件加密路径。
- 未修改三次握手前管理帧路径。
- 日志仍不输出原始密钥、完整 PN/RSC 或明文负载，只输出长度、状态和 PN 尾部摘要。

### 验证

命令：

```sh
git diff --check -- package/network/services/hostapd/patches/991-pwl-data-rkcrypto-objects.patch package/network/services/hostapd/patches/994-pwl-sta-three-way-data-key-hooks.patch package/network/services/hostapd/src/wpa_supplicant/pw_three_way_handshake.c package/network/services/hostapd/src/src/common/pwlwkf.h
make package/network/services/hostapd/compile V=s -j$(nproc) > /tmp/pwl_ap_sta_msg3_key_compile_escalated.log 2>&1
```

结果：

- 外部权限编译通过，hostapd 与 wpa_supplicant 均完成 IPK 打包。
- hostapd 二进制包含：
  - `PWL_HS_AP_MSG3_CHECK`
  - `PWL_HS_AP_MSG3_HIT`
  - `PWL_DATA_KEY_INSTALL_AP`
- wpa_supplicant 二进制包含：
  - `PW_HS: open assoc success, entering custom three-way handshake`
  - `PWL_GetSTAAuthConf`
  - `PWL_DATA_KEY_INSTALL_STA`
  - `PWL_DATA_CRYPTO_STA`
- 生成包：
  - `bin/packages/aarch64_generic/base/hostapd-common_2023-06-22-599d00be-1.2_aarch64_generic.ipk`
  - `bin/packages/aarch64_generic/base/hostapd_2023-06-22-599d00be-1.2_aarch64_generic.ipk`
  - `bin/packages/aarch64_generic/base/wpa-supplicant_2023-06-22-599d00be-1.2_aarch64_generic.ipk`
  - `bin/packages/aarch64_generic/base/rkcrypto1_1.2.0-1_aarch64_generic.ipk`

## 2026-06-28 mac80211 PWL key 接入补丁重编译打包

### 备份

- 修改前备份：`codex_backups/pwl_mac80211_rebuild_fix_20260628_171008/prechange_files.tar.gz`
- 修改前 diff：`codex_backups/pwl_mac80211_rebuild_fix_20260628_171008/prechange.diff`

### 背景

- 发现 `bin/targets/rockchip/armv8/packages/kmod-mac80211_6.12.38+6.6.15-1_aarch64_generic.ipk` 仍是 2026-06-15 旧产物。
- 拆旧包检查 `mac80211.ko`，未发现 `PWL_KEY_ALLOC`、`PWL_KEY_SW_ONLY`、`PWL_KEY_FREE` 字符串。
- 重新编译时，`990-pwl-data-cipher-suite.patch` 在 OpenWrt backports `net/mac80211/main.c` 上套补丁失败；原因是 backports 源码使用 `kmemdup(...)`，补丁按另一个源码形态写成了 `kmemdup_array(...)`。

### 做了什么

- 修正 `package/kernel/mac80211/patches/subsys/990-pwl-data-cipher-suite.patch` 中 `net/mac80211/main.c` hunk 的原始上下文，使其匹配 backports-6.6.15。
- 重新编译 `package/kernel/mac80211`，补丁已能干净套入，`cfg80211.ko` 和 `mac80211.ko` 编译完成。
- 使用外部权限完成 fakeroot IPK 打包。

### 验证

命令：

```sh
make package/kernel/mac80211/compile V=s -j$(nproc) > /tmp/pwl_mac80211_rebuild_20260628_fix1.log 2>&1
make package/kernel/mac80211/compile V=s -j$(nproc) > /tmp/pwl_mac80211_rebuild_20260628_fix1_escalated.log 2>&1
```

结果：

- 普通沙箱编译已完成 `.ko`，但 fakeroot 打包失败：
  - `fakeroot daemon: socket (Operation not permitted)`
- 外部权限编译/打包返回 0。
- 新包时间戳：
  - `kmod-cfg80211_6.12.38+6.6.15-1_aarch64_generic.ipk`: `2026-06-28 17:13:14`
  - `kmod-mac80211_6.12.38+6.6.15-1_aarch64_generic.ipk`: `2026-06-28 17:13:14`
- 拆新 `kmod-mac80211` 包确认 `mac80211.ko` 包含：
  - `mac80211: PWL_KEY_ALLOC cipher=0x%08x keyidx=%d seq_len=%zu`
  - `PWL_KEY_SW_ONLY keyidx=%d cipher=0x%08x no_hw_upload`
  - `mac80211: PWL_KEY_FREE keyidx=%d`

### 测试包

- 目录：`pwl_mac80211_key_accept_aarch64_generic_6.12.38_20260628/`
- 压缩包：`pwl_mac80211_key_accept_aarch64_generic_6.12.38_20260628.tar.gz`
- 内容：
  - `kmod-cfg80211_6.12.38+6.6.15-1_aarch64_generic.ipk`
  - `kmod-mac80211_6.12.38+6.6.15-1_aarch64_generic.ipk`
  - `kmod-crypto-cmac_6.12.38-1_aarch64_generic.ipk`
  - `kmod-crypto-ccm_6.12.38-1_aarch64_generic.ipk`
  - `kmod-crypto-gcm_6.12.38-1_aarch64_generic.ipk`
  - `hostapd-common_2023-06-22-599d00be-1.2_aarch64_generic.ipk`
  - `iw`、`iwinfo`、`libiwinfo`、`libnl-tiny`、`libuci`、`libubus`、`wireless-regdb` 依赖包
  - `SHA256SUMS`

SHA256：

```text
f27fb17bde48f637a7e3096a7342a88852a75bb1a387d19de4291ee5aaa07fc1  pwl_mac80211_key_accept_aarch64_generic_6.12.38_20260628.tar.gz
d3d4672904f592988c6d1177be9046ad87ed2557f31e0d2f91dfa0716fb47eaf  pwl_mac80211_key_accept_aarch64_generic_6.12.38_20260628/kmod-cfg80211_6.12.38+6.6.15-1_aarch64_generic.ipk
e5d823e01eee6d36c1ac8b1bb14dfef4702ffca94dc0a4f0e0dcf9d505957e78  pwl_mac80211_key_accept_aarch64_generic_6.12.38_20260628/kmod-mac80211_6.12.38+6.6.15-1_aarch64_generic.ipk
```

### 注意

- 该测试包只适用于 `aarch64_generic / kernel 6.12.38-1-05010e51be2eb9670e3a324b374fdb95`。
- 这次只验证 mac80211/cfg80211 能接住 PWL key/cipher，并阻止 ath11k 接管 PWL key；正式数据帧 TX/RX 加解密尚未实现。

## 2026-06-28 AP Beacon PWL_AEAD 链路恢复

### 备份

- 修改前备份：`codex_backups/pwl_restore_ap_beacon_20260628/prechange_files.tar.gz`

### 背景

- 板端 `hostapd -dd hostapd_2g.conf` 只能看到 `PWL_HS_AP_L2[...] listening` 和 `AP-ENABLED`，缺少旧 AP 启动阶段的大量 `MY_KEY_MGMT` / `PWL_AEAD` 日志。
- 对比后确认：当前 `aarch64_generic` hostapd 只编入了 AP 三次握手 L2/data key 代码，未编入旧 Beacon PWL_AEAD 生成链路。

### 做了什么

- 恢复 AP Beacon/Probe Response 侧 PWL_AEAD 辅助源码：
  - `custom_beacon.c/.h`
  - `pwl_key_lib.c/.h`
  - `pwl_parse_data.c/.h`
  - `pwl_definitions.h`
  - `pwl_info_provider.c`
  - `common/custom_auth_defs.h`
- 更新 `991-pwl-data-rkcrypto-objects.patch`，让 hostapd 同时编入 Beacon PWL_AEAD 对象和现有 `pwl_hs_ap.o`。
- 新增 `995-pwl-restore-ap-beacon-ie.patch`：
  - 在 `hostapd.h` 恢复 Beacon PWL 安全参数缓存、计数器和 TLV 结构。
  - 在 `beacon.c` 恢复 Beacon 和 Probe Response 的 PWL_AEAD IE 插入点。
  - PWL_AEAD 生成失败时只打印错误并跳过，不再破坏原始 Beacon/Probe Response 构造。
- 扩展 `common/pwlwkf.h` 的固定测试桩，补回 `PWL_GetAPSecPara()` 和固定管理帧 key 定义。

### 验证

命令：

```sh
make package/network/services/hostapd/clean package/network/services/hostapd/compile V=s -j$(nproc) > /tmp/pwl_restore_ap_beacon_hostapd_build.log 2>&1
make package/network/services/hostapd/compile V=s -j$(nproc) > /tmp/pwl_restore_ap_beacon_hostapd_build_escalated.log 2>&1
```

结果：

- 普通沙箱编译和链接通过，打包阶段因 `fakeroot daemon: socket (Operation not permitted)` 失败。
- 外部权限重跑打包返回 0。
- 最终 IPK 中的 `/usr/sbin/hostapd` 已确认包含：
  - `MY_KEY_MGMT: Generating/refreshing beacon key/params`
  - `CUSTOM_AUTH: AP key (fixed)`
  - `PWL_AEAD`
  - `PWL_HS_AP_L2`
  - `PWL_HS_AP_MSG3_HIT`
  - `PWL_DATA_KEY_INSTALL_AP`

### 测试包

- 目录：`pwl_hostapd_ap_beacon_restore_aarch64_generic_20260628/`
- 压缩包：`pwl_hostapd_ap_beacon_restore_aarch64_generic_20260628.tar.gz`
- SHA256：`d042b8ba67f117144cdc0ebbb9b8a79ca4da5b9ce2690ba37335bbe8ed5549a8`
- 内容：
  - `hostapd_2023-06-22-599d00be-1.2_aarch64_generic.ipk`
  - `hostapd-common_2023-06-22-599d00be-1.2_aarch64_generic.ipk`
  - `wpa-supplicant_2023-06-22-599d00be-1.2_aarch64_generic.ipk`
  - `SHA256SUMS`

## 2026-06-28 hostapd-only 回滚到三次握手/data-key 基线

### 备份

- 回滚前备份：`codex_backups/pwl_hostapd_only_rollback_20260628_182207/pre_rollback_files.tar.gz`

### 做了什么

- 按现场要求只回滚 hostapd 侧 Beacon/PWL_AEAD 恢复改动。
- 删除本轮 Beacon 恢复新增内容：
  - `995-pwl-restore-ap-beacon-ie.patch`
  - `custom_beacon.c/.h`
  - `pwl_key_lib.c/.h`
  - `pwl_parse_data.c/.h`
  - `pwl_definitions.h`
  - `pwl_info_provider.c`
  - `common/custom_auth_defs.h`
- 从 `codex_backups/pwl_restore_ap_beacon_20260628/prechange_files.tar.gz` 恢复 hostapd 侧 `991-994`、`src/ap`、`src/common` 到 Beacon 恢复前状态。
- wpa_supplicant 源码未做回滚和新增修改。

### 验证

- `hostapd` 二进制不再包含：
  - `PWL_AEAD`
  - `MY_KEY_MGMT`
  - `custom_beacon`
- `hostapd` 二进制仍包含：
  - `PWL_HS_AP_L2`
  - `PWL_HS_AP_MSG3_CHECK`
  - `PWL_DATA_KEY_INSTALL_AP`
- 沙箱内编译通过到链接阶段，打包因 fakeroot 权限失败；外部权限重跑 `make package/network/services/hostapd/compile V=s -j$(nproc)` 返回 0。

### 测试包

- 目录：`pwl_hostapd_only_rollback_msg3_base_aarch64_generic_20260628/`
- 压缩包：`pwl_hostapd_only_rollback_msg3_base_aarch64_generic_20260628.tar.gz`
- SHA256：`0381d8296218c03005e2cbc7a397852579b515ddaca3a126fcb043bdfed8fc97`
- 内容只包含 hostapd 相关包：
  - `hostapd_2023-06-22-599d00be-1.2_aarch64_generic.ipk`
  - `hostapd-common_2023-06-22-599d00be-1.2_aarch64_generic.ipk`

## 2026-07-09 AP 侧补充 data key install

### 备份

- 变更前备份：`codex_backups/pwl_ap_data_key_install_20260709_114433/prechange_files.tar.gz`

### 做了什么

- 不改 Beacon/Auth/Assoc/custom_beacon 等前置管理链路，只在 AP 三次握手 MSG3 完成点补 data key install。
- AP 侧 `PWL_GetAPAuthRes` 输出现在会缓存：
  - 期望的 `AuthConf/BRes`
  - `unicast_key/bcast_key`
  - `GPN/SSID key`
- MSG3 收到后先校验 `AuthConf/BRes`，再安装 AP data crypto 上下文并调用 `hostapd_drv_set_key(... WPA_ALG_PWL_SM4_OFB_CMAC ... KEY_FLAG_RX_TX)`。
- data key install 成功后才进入 `PWL_HS_AP_SM_COMPLETED` 并 authorize STA；失败时丢弃 MSG3，不再放行数据口。
- hostapd 链接新增 `../src/common/pwl_data_crypto.o`，复用现有 data crypto 上下文。

### 验证

命令：

```sh
make package/network/services/hostapd/clean package/network/services/hostapd/compile V=s -j$(nproc) > /tmp/pwl_ap_data_key_install_compile_20260709_120209.log 2>&1
```

结果：

- 返回 0，生成 `hostapd_2023-06-22-599d00be-1.2_aarch64_generic.ipk`。
- IPK 内 `/usr/sbin/hostapd` 已确认包含：
  - `PWL_DATA_KEY_INSTALL_AP`
  - `PWL_DATA_CRYPTO_AP`
  - `PWL_HS_AP_MSG3_CHECK`

## 2026-07-09 data key install 改为追加在三次握手完成之后

### 备份

- AP 调整前备份：`codex_backups/pwl_ap_data_key_append_after_completed_20260709_163219/prechange_files.tar.gz`
- STA 调整前备份：`codex_backups/pwl_sta_data_key_append_after_completed_20260709_163317/prechange_files.tar.gz`

### 做了什么

- 按现场要求恢复三次握手状态机原有完成顺序，不让 data key install 阻断 `MSG3 -> COMPLETED`。
- AP 侧顺序调整为：
  - `PWL_HS_AP_MSG3_HIT`
  - `PWL_HS_AP_SM_MSG2_SENT -> PWL_HS_AP_SM_COMPLETED`
  - `pwl_hs_ap_authorize_sta()`
  - 最后追加 `PWL_DATA_KEY_INSTALL_AP`
- STA 侧顺序调整为：
  - `MSG3` 发送成功
  - `PW_HS_STATE_MSG3_SENT`
  - `pw_hs_complete()` / `PW_HS_STATE_COMPLETED` / `WPA_COMPLETED`
  - 最后追加 `PWL_DATA_KEY_INSTALL_STA`
- 未修改 Beacon/Auth/Assoc/custom_beacon 等前置管理帧链路。

### 验证

命令：

```sh
make package/network/services/hostapd/clean package/network/services/hostapd/compile V=s -j$(nproc) > /tmp/pwl_append_data_key_after_completed_compile_20260709_163343.log 2>&1
```

结果：

- 返回 0。
- 新 `wpa_supplicant` 二进制仍包含：
  - `PW_HS: open assoc success`
  - `PW_HS: MSG1 sent success`
  - `PW_HS: PWL three-way handshake completed successfully`
  - `PWL_DATA_KEY_INSTALL_STA`

## 2026-07-10 移除认证/关联阶段 AP 管理密钥下发

### 边界

- Beacon、Authentication、Association 阶段不向 mac80211 下发密钥。
- 认证/关联管理帧由 AP/STA 用户态 GmSSL 软件路径负责加解密。
- 只有三次握手完成后，正式数据密钥才允许通过 PWL cipher 安装到 mac80211。

### 备份

- `codex_backups/remove_ap_preauth_key_install_20260710_152745/prechange_files.tar.gz`
- `codex_backups/remove_ap_preauth_key_install_20260710_152745/prechange.diff`

### 修改

- 删除 `src/ap/pwl_key_lib.c` 在 Beacon 安全参数生成时调用
  `hostapd_drv_vendor_cmd()` 下发固定管理密钥的逻辑。
- STA 原有 `skip_vendor_key_install=1` 保持不变。
- 未修改扫描、认证、关联状态机、trigger 格式、mac80211 和 `pwlwkf.h`。

### 验证

- 编译命令：

```sh
make package/network/services/hostapd/compile V=s -j$(nproc) \
  2>&1 | tee /tmp/pwl_remove_ap_preauth_key_install_20260710.log
```

- 返回码：`0`。
- `pwlwkf.h` SHA256 保持为
  `137b7231314fc0c1e46a4b476ef513dc4de516918555a9a884948a6eba5a9b52`。

## 2026-07-10 恢复 PWL V0.3r / wxtcode Vendor OUI

### 问题

- 现场 AP Beacon 携带 `00:e0:fc`，STA 却按当前测试常量
  `00:ee:ff:fe` 判断，导致正确的 PWL Vendor IE 被报告为 OUI 不匹配。
- 后续 `sme_custom_auth_pwl_aead_present()` 同样查找
  `0x00eefffe`，导致 `protect=0`，认证请求没有进入 PWL trigger 路径。

### 协议和备份基准

- `PWL消息格式V0.3r_副本.pdf` 第 1.5 节规定 PWL 二次封装 Vendor OUI
  为 `00-E0-FC`。
- `doc/wxtcode_副本.zip` 的 AP 使用 `00:e0:fc:fe`；STA 扫描按
  `00:e0:fc` 识别，认证能力判断使用完整 `00:e0:fc:fe`。
- 修改前备份：
  `codex_backups/restore_pwl_oui_wxt_v03r_20260710_160856/`。

### 修改

- AP `src/ap/pwl_definitions.h`：恢复 Vendor IE 为 `00:e0:fc:fe`。
- STA `wpa_supplicant/pwl_sta_key.h`：恢复 wxt OUI 常量
  `00:e0:fc`，保留原始 `PWL_OUI_TYPE=0x01`。
- STA `wpa_supplicant/bss.c`：恢复 wxt 扫描行为，只按文档三字节 OUI
  `00:e0:fc` 识别 PWL Vendor IE。
- STA `wpa_supplicant/sme.c`：认证能力判断恢复为完整 Vendor type
  `0x00e0fcfe`，并继续检查内部 `PWL_AEAD tag=0x21`。
- 未修改 Auth/Assoc 状态机、trigger 格式、管理密钥策略、mac80211 和
  `pwlwkf.h`。

### 验证

- 编译命令：

```sh
make package/network/services/hostapd/compile V=s -j$(nproc) \
  2>&1 | tee /tmp/pwl_restore_oui_wxt_v03r_20260710.log
```

- 返回码：`0`。
- 编译仍有既有 `sm4_ofb_encrypt` 隐式声明警告，本轮未扩大范围处理；OUI
  恢复本身无编译错误。
- `pwlwkf.h` SHA256 保持为
  `137b7231314fc0c1e46a4b476ef513dc4de516918555a9a884948a6eba5a9b52`。

## 2026-07-10 最终全流程 OUI/type 严格对齐

### 现场回归

- 附近非目标 AP `xd-wlan` 携带 Vendor IE `00:e0:fc:40`。
- STA 扫描只检查三字节 OUI 时会误进入 PWL 解密，造成日志噪声和 BSS 过滤。

### 最终分层格式

- PWL Beacon/Probe Response 外层 Vendor IE：`00:e0:fc:fe`。
- Beacon 内部必选 PWL tags：`0x26/0x20/0x21`。
- Auth/Assoc trigger：`00:90:4c:a1`，不与 Beacon OUI 混用。
- PWLOL 三次握手：OUI `00:e0:fc`、type `0x01`、Ethertype `0x88b4`。
- 正式数据 cipher suite：`00:e0:fc:01`。

### 修改和备份

- 备份：`codex_backups/final_fullflow_oui_alignment_20260710_165648/`。
- `wpa_supplicant/pwl_sta_key.h`：`PWL_OUI_TYPE` 统一为 `0xfe`。
- `wpa_supplicant/bss.c`：扫描严格检查完整 `00:e0:fc:fe`，不再把
  `00:e0:fc:40` 误判为项目 PWL Beacon。
- AP `00:e0:fc:fe` 和 STA `sme.c` 的 `0x00e0fcfe` 保持一致。
- 未修改认证/关联状态机、密钥下发边界、mac80211 和 `pwlwkf.h`。

### 验证

- 全量清理重编命令：

```sh
make package/network/services/hostapd/clean \
     package/network/services/hostapd/compile V=s -j$(nproc) \
  2>&1 | tee /tmp/pwl_final_fullflow_alignment_build_20260710.log
```

- 返回码：`0`。
- 发布目录：`bin/pwl_fullflow_oui_aligned_20260710/`。
- 裸二进制：
  - AP：`bin/pwl_fullflow_oui_aligned_20260710/ap/hostapd`
  - STA：`bin/pwl_fullflow_oui_aligned_20260710/sta/wpa_supplicant`
- 构建目录复核：AP、STA 扫描、STA 认证均为 `00:e0:fc:fe`，活动源码无
  `00:ee:ff:fe` 残留。
- `pwlwkf.h` SHA256 保持为
  `137b7231314fc0c1e46a4b476ef513dc4de516918555a9a884948a6eba5a9b52`。
- 编译仍有既有 `sm4_ofb_encrypt` 隐式声明警告，本轮未修改该接口。

## 2026-07-10 修正 STA PWL IE 查找链路

### 问题

- PWL 扫描解密从 `wpa_scan_res.ie_len` 的主 IE 缓冲区读取
  `00:e0:fc:fe`。
- Auth/Assoc 能力判断只使用 `wpa_bss_get_vendor_ie_beacon()`，当 nl80211
  没有提供独立 `beacon_ie_len` 时，同一条扫描结果会错误得到 `protect=0`。

### 修改

- 保留 wxtcode 的扫描、认证、关联状态机和完整 `00:e0:fc:fe + 0x21`
  检查。
- STA 认证/关联能力判断优先查 Beacon IE；缺失时回退到主 scan/probe IE。
- 日志增加 `source=beacon|scan/probe` 以及 `beacon_ie_len/ie_len`。
- AP、mac80211、trigger、密钥下发边界和 `pwlwkf.h` 均未修改。

### 验证

- 执行 hostapd clean + compile，返回码 `0`。
- 发布目录：`bin/pwl_wxt_remote_ie_lookup_fix_20260710/`。

## 2026-07-13 PWL custom-auth 管理帧 TX/RX 钩子

### 边界

- 保留现有扫描、认证、关联和 PWLOL 三次握手状态机。
- Auth/Assoc 使用独立 `sdata->custom_auth` 软件管理上下文，不调用标准
  data `set_key`，不上传无线硬件。
- 三次握手后的 PWL data cipher/key 路径保持在 `990` 补丁中。
- 内核不能调用用户态 GmSSL；管理帧钩子移植 wxtcode 的软件 SM4-OFB 和
  SM4-CBC-MAC 等价实现。

### 备份

- `codex_backups/pwl_custom_auth_tx_rx_20260713_110452/`
- 包含修改前原文件、`prechange.diff` 和 `pwlwkf.h` SHA256。

### 实现

- 新增固化补丁：
  `package/kernel/mac80211/patches/subsys/991-pwl-custom-auth-mgmt-tx-rx.patch`。
- TX hook 位于 `ieee80211_tx()` 前，只处理带 trigger 的 Auth/Assoc 帧。
- RX hook 位于 `ieee80211_rx_h_decrypt()` 前，完成解密、MIC、PN replay 和
  trigger 校验后恢复标准管理帧。
- 新增独立 management-context vendor commands：
  `00:90:4c/0x0001` 设置，`00:90:4c/0x0002` 清除。
- STA 在 AuthReq 前设置 32-byte management key + 16-byte initial PN。
- AP 在首次生成 Beacon 安全参数后设置当前固定测试 management key。
- 日志只记录帧类型、长度、MAC、PN 低字节和失败原因，不记录完整 key、PN、
  MIC 或解密载荷。
- `pwlwkf.h` 未修改。

### 编译验证

- mac80211 初步编译：`/tmp/pwl_custom_auth_tx_rx_stage1_20260713.log`，返回码 0。
- mac80211 clean build：`/tmp/pwl_custom_auth_tx_rx_clean_20260713.log`，返回码 0。
- hostapd/wpa_supplicant clean build：
  `/tmp/pwl_custom_auth_userspace_clean_20260713.log`，返回码 0。
- 新 ipk 内 `mac80211.ko` 同时包含 `CUSTOM_AUTH TX/RX/MGMT_CONTEXT` 和
  `PWL_KEY_ALLOC/SW_ONLY/FREE`。
- `root-rockchip` 存在 2026-03-31 旧模块，发布目录只使用 2026-07-13 新 ipk。

### 发布

- `bin/pwl_custom_auth_tx_rx_6.12.38_20260713/`

## 2026-07-13 恢复 hostapd/wpa_supplicant 完整调试日志

### 原因

- OpenWrt `.config` 设置 `CONFIG_WPA_MSG_MIN_PRIORITY=3`，编译参数为
  `-DCONFIG_MSG_MIN_PRIORITY=3`。
- `MSG_DEBUG` 和 `MSG_INFO` 在编译阶段被裁掉，因此运行 `hostapd -dd` 也无法显示
  启动、Beacon、认证和关联日志。

### 修改

- 修改 `.config`：`CONFIG_WPA_MSG_MIN_PRIORITY=0`。
- 只改变日志编译级别，不修改扫描、认证、关联、custom-auth TX/RX、三次握手、
  key 生命周期或帧格式。
- 修改前备份：`codex_backups/hostapd_full_debug_20260713_134907/`。

### 验证

- clean build 日志：`/tmp/pwl_hostapd_full_debug_20260713.log`。
- 返回码：0。
- 编译参数确认 `-DCONFIG_MSG_MIN_PRIORITY=0`。
- 发布目录：`bin/pwl_custom_auth_tx_rx_full_debug_6.12.38_20260713/`。

## 2026-09-15 T68M PWL AP / 第三方 STA 互操作修复（无人值守）

### 边界、备份与分支

- 保持分支 `fix/t68m-pwl-third-party-interop-20260915`，origin 已核对为 `git@github.com:llZLF/openwrt.git`。初始暂存区为空；原工作树包含大量用户修改和未跟踪源码，不做 reset/checkout/clean，不纳入无关修改。
- 开发前备份 `/home/lyc/codex_backups/pwl-third-party-interop-20260915-173108`；Codex 配置备份 `/home/lyc/codex_backups/codex-config-pre-gpt6-20260915-211500`。
- 本轮额外服务器快照 `/home/lyc/codex_backups/pwl-interop-audit-20260915-211909.tar.gz`。未向 Mac 写入任何备份。
- 全部过程文件：`/home/lyc/codex_runs/t68m-pwl-third-party-interop-20260915/`，其中 `progress.md` 持续记录阶段，`initial-status.txt` 保存初始工作树状态。
- 用户最新要求覆盖原并发计划：所有可并行编译显式使用 `make -j64`，只有 `make defconfig` 等配置步骤串行。

### 协议审计与修复

对照 `doc/PWL消息格式V0.3r_副本.pdf`（运行目录保存 pdftotext 文本），审计发现半成品仍使用全局管理 PN、MSG3 后额外 BNotify/BRes 私有确认、截断 API TLV 部分成功、完成态 MSG1 重启及不完整回滚。

- MSG1 严格检查完整 RSNE：Version、Group/Pairwise Cipher、AKM、Capabilities、PMKID Count/List、可选 Group Management Cipher；禁止重复 RSNE、长度不符、缺失 Capabilities/PMKID Count、非本实现支持的套件、MFPR/MFPC 不一致。标准 RSNE/TIE 保持 IEEE 小端字段；PWL API UINT16/UINT32/UINT64 用大端。
- MSG2 包含完整 RSNE（包括零 PMKID Count）、恰好两个 TIE、AuthRes、BNotify；`GetAPAuthRes` 的 AAD 与发送的两个 TIE 直接复用同一字节缓冲区。
- `GetAPSecPara` 的 BeaconInterval/Timestamp 改为大端，输入空间校验由错误的 11 字节改为实际 14 字节；`InitSecDev` 修正空间校验与 UINT32 大端。`ClearSTAInAP` 原来误传裸 STA MAC，现按文档封装 DevNo/APMAC/STAMAC。
- 管理 PN 逐 STA 保存：MSG1=PNSTA、MSG2=PNSTA+1、MSG3=PNSTA+2，检查 128 位溢出。完整 MSG1 相同时重发缓存 MSG2，定时重传也使用原帧/原 PN，不重调 UKey，不延长总重试期限。
- `sta_info` 保存关联期间 PN 使用上限，即使失败清空握手上下文，同 PN 也不能重新生成密文。完成态 MSG1 不重启；MSG3 重放不重装、不重新授权、不拆连接。连接表满时拒绝新上下文，不驱逐已有连接。
- MSG3 验证自身 AuthConf+BRes 后立即安装 PTK 和正式 GTK，驱动授权成功后才标记 COMPLETED。删除握手后额外 BNotify/等待第二个 BRes 的私有流程。接受文档 MSG3 的 StdIE 并校验 RSNE/协商能力；兼容仅含 AuthConf+BRes 的 MSG3。
- 严格拒绝错误 PC、未关联 STA、重复 Tag、截断/错误分片及错误 PN/MIC。失败撤销端口授权、删除本次 PTK、清理 UKey/定时器/握手缓存；若本次尝试切换 GTK 失败，删除本次 GTK 并生成新的随机 bootstrap GTK。其他已连接 STA 使用的共享正式 GTK 不删除。
- real UKey 模式不发送模拟 PLxx 密钥轮换消息，保留既有 PN 监控。实际设备的完整定时换钥/长期运行仍需正式 UKey 端到端验证。
- Beacon RSNE provider 不再修改静态 AKM 字节，避免跨调用保留不支持的 AKM 值。

### T68M / UKey 配置

- `CONFIG_TARGET_rockchip_armv8_DEVICE_lyt_t68m_pwl_ap=y` 为唯一选中 profile；`t68m-pwl-ap`、8822ce/firmware、r8125 regular、PWL/RK crypto、`gmssl`、`key_lib`、USB storage、SCSI generic 均为 y。
- 专用 AP profile 和包均包含 `kmod-usb-storage`、`kmod-scsi-generic`。r8125 regular 与 RSS 互斥，AP profile 统一为 regular，避免两个包争用 r8125.ko。旧 RK3562/T68M STA/RNDIS profile 和对应角色/gadget 包未选中。
- 专用 AP init 最多等待 15 秒，必须看到可读写字符设备 `/dev/sg0` 才准备接口、启动 hostapd；procd 显式设置 `PWL_UKEY_MODE=real`、`PWL_UKEY_DEVICE=/dev/sg0`。未修改通用 wpad/hotplug 启动逻辑。

### 离线测试及构建命令

命令从 `/home/lyc/lede` 执行，日志均在上述运行目录。测试脚本内部通过 `make -j64` 构建独立原生测试。

```sh
PWL_TEST_OUT=/home/lyc/codex_runs/t68m-pwl-third-party-interop-20260915/native-final \
  sh package/network/services/hostapd/src/src/ap/tests/run-offline.sh
PWL_TEST_OUT=/home/lyc/codex_runs/t68m-pwl-third-party-interop-20260915/sanitized-final \
  PWL_TEST_CFLAGS='-fsanitize=address,undefined -fno-omit-frame-pointer -fno-pie -no-pie' \
  sh package/network/services/hostapd/src/src/ap/tests/run-offline.sh
sh -n package/pwl/t68m-pwl-ap/files/t68m-pwl-ap.init
sh package/pwl/t68m-pwl-ap/tests/init-test.sh
make defconfig
make -j64 package/network/services/hostapd/compile V=s
make -j64 package/kernel/linux/compile package/kernel/mac80211/compile \
  package/kernel/r8125/compile package/pwl/t68m-pwl-ap/compile V=s
make -j64 target/linux/compile V=s
```

- `offline-final.log`、`sanitized-final.log`：协议测试 81 checks / 0 failures；生产 dispatcher 集成测试 1395 checks 通过，包括 10,000 组畸形输入。ASan/UBSan 无报告。集成测试直接 include 生产 hostapd.c，只有 UKey、密码运算、驱动/平台边界为 mock，不能据此宣称正式密码设备或空口互通通过。
- `init-test.log`：缺设备、普通文件、目录全部拒绝；字符设备替身 `/dev/null` 仅用于离线门禁和 real 环境变量测试，无硬件验证含义。
- `defconfig-final.log` / `config-check.log`：配置保存返回 0，目标/profile/模块检查通过；原有 hostapd 与 wpa-supplicant provider Kconfig 递归诊断及缺少 qiyougamebooster 的 feed 警告已记录，实际交叉编译继续验证。
- `hostapd-build.log`：交叉编译返回 0；`cross-source-check.log` 核对实际编译源与工作树源哈希一致，ELF 为 AArch64，动态依赖包含 libpwlwkf.so、libgmssl.so.3。
- `kmods-build.log`：首次相关包编译返回 0，但检查发现旧内核 CONFIG_CHR_DEV_SG 未启用，生成空 sg 包，不能视为完成。已追加 `target/linux/compile -j64` 重新生成内核配置/sg.ko；最终重打包和镜像核验结果在本节后续追加。

### 明日板端测试步骤（尚未执行）

1. 保留串口/有线管理通道，先备份板上配置；核对本日志最终产物 SHA256、机型为 LYT T68M。将最终 sysupgrade 镜像传到板端，先执行 `sysupgrade -T /tmp/<镜像>`，再按板端既定升级流程刷写；需要清除旧 STA 角色配置时，先备份后使用 `sysupgrade -n`。
2. 冷启动前插入正式 UKey。检查 `dmesg | grep -Ei 'usb|scsi|sg[0-9]|rtw|8822|r8125'`、`ls -l /dev/sg0`、`test -c /dev/sg0 && test -r /dev/sg0 && test -w /dev/sg0`；`sg` 自动加载，USB storage 在本内核为内建，未必出现 usb-storage.ko。
3. 确认 `/etc/pwl-role` 为 AP；`/etc/init.d/t68m-pwl-ap restart`，`logread -e PWL` 应显示 real UKey open/init 成功、`fallback_to_sim=0`，且不会出现 simulated GetAPAuthRes。检查 `/proc/$(pidof hostapd)/environ` 中两个 PWL_UKEY 环境变量。
4. 使用第三方 STA 扫描 `pw2g`，完成 OPEN Auth/Assoc，抓取三条 PWLOL（可用 `tcpdump -i wlan0 -s0 -w /tmp/pwl-interop.pcap ether proto 0x88b4`，必要时另用 monitor 抓空口）。核对完整 RSNE、MSG2 两个 TIE、PNSTA/+1/+2；MSG3 已携带 AuthConf+BRes，AP 不再额外发握手 BNotify。
5. 日志应按 MSG1→MSG2_SENT→MSG3 PTK/GTK authorized→COMPLETED 结束。STA 获得 `192.168.50.0/24` 地址后 ping `192.168.50.1`，测试双向数据、ARP/DHCP 和组播。检查 driver authorized 标志、PTK/GTK 安装次数及内核丢包日志。
6. 人为丢失 MSG2/MSG3，检查缓存帧与 PN 不变；完成连接后重放 MSG1/MSG3，检查不重装密钥、不掉线。用畸形 IE/重复 Tag/错误 PC/PN/未关联 STA 检查失败拒绝。两台 STA 并发检查 PN 独立和共享 GTK 行为。
7. 不插 UKey 冷启动或停服务后拔出 UKey再启动，等待结束后 hostapd 不应启动；错误/不可用 UKey 不应回退模拟。收集 pcap、logread、dmesg、hostapd STA 状态作为真实互通结论。

实机限制：本服务器无正式 UKey 和第三方 STA，尚未做 USB 识别、真实 API 响应格式、空口管理帧密码处理、数据收发、续期换钥和长期稳定性测试。产物只表示代码/离线/交叉构建状态，不表示实机互通已通过。

### 最终构建与镜像核验结果

- `kernel-build.log` / `.rc`：`make -j64 target/linux/compile V=s` 返回 0，生成 sg.ko。
- `kmods-rebuild.log` / `.rc`：相同相关 kmod/AP 包命令以 `-j64` 重跑返回 0，sg 包不再为空。
- `image-build.log` / `image-build.rc`：`make -j64 V=s` 完整构建返回 0，生成 ext4 与 squashfs 两个 T68M PWL AP sysupgrade 镜像。
- `verify-artifacts.py` / `artifact-verification.log`：从 gzip 镜像解析 MBR 并提取实际 squashfs rootfs；首次普通用户解包仅因不能创建 /dev/console 返回 2，调整为排除 dev 设备节点重新提取后全部核验通过，不需要 root 权限。
- 镜像包含 `/usr/lib/libpwlwkf.so`、`libgmssl.so.3.1`、新的 hostapd、专用 AP init/配置/AP role、S99/K10 启动链接、65-scsi-generic 自动加载、sg.ko、rtw88_8822ce.ko、r8125.ko、pwl-sm4-ofb.ko、rk_crypto.ko。
- 镜像 manifest、rootfs opkg status 和包索引一致；旧 STA/RNDIS 角色和 r8125-rss 不在镜像中。USB storage 内建由内核 CONFIG_USB_STORAGE=y 及 vmlinux 中 usb_stor_probe1 符号证明。sg ipk 内容确有 sg.ko。
- `binary-verification.log`：核对 AArch64 ELF、模块 vermagic 及 hostapd 实际导入 PWL_GetAPAuthRes/ClearSTAInAP/OpenCard/GetAPSecPara，未编译成固定测试 API 替身。OpenWrt sstrip 移除了用户态 ELF section headers，普通 readelf -Ws 无法解析；改用 `readelf -D -Ws` 从动态程序段验证。
- 镜像路径及 SHA256：

```text
dc4b009c2507016e5577770ca48fee83d438dbeef167a26c0fb610e46d596419  /home/lyc/lede/bin/targets/rockchip/armv8/openwrt-rockchip-armv8-lyt_t68m_pwl_ap-ext4-sysupgrade.img.gz
e968d26eebdeb2ffa96eeacca9402872e12143cb5a4ed93d93e01c4796450f39  /home/lyc/lede/bin/targets/rockchip/armv8/openwrt-rockchip-armv8-lyt_t68m_pwl_ap-squashfs-sysupgrade.img.gz
```

提交/推送：仅暂存本任务文件（.config 因被忽略而明确 force-add 单文件），提交信息使用 fix: 前缀；只推送当前新分支到已核对的 GitHub origin，禁止 force push。精确提交 SHA、远端推送结果和最终复核信息另写入运行目录 progress.md/final.md，避免提交对象自引用。

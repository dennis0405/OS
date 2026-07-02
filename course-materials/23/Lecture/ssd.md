### Solid State Drives (SSDs) {toggle="true"}
	#### 주제 {toggle="true"}
		- NAND flash 기반 SSD의 내부 동작과 OS 관점의 implication.
		- HDD와 달리 seek가 없지만, erase-before-write와 제한된 P/E cycle 때문에 controller/FTL이 중요.

### Flash Memory Cell {toggle="true"}
	#### Floating gate transistor {toggle="true"}
		- Flash cell은 floating gate에 전자를 가두어 bit를 저장.
		- Floating gate는 oxide layer로 절연되어 있어 전자가 장기간 유지될 수 있음.
		- 전원이 없어도 data가 남으므로 persistent storage로 사용 가능.

### Flash Memory Characteristics {toggle="true"}
	#### Erase-before-write {toggle="true"}
		- Read: 저장된 값을 읽음.
		- Program/write: bit를 **1 -> 0** 으로 바꿈.
		- Erase: bit를 **0 -> 1** 로 되돌림.
		- 이미 program된 page를 임의로 overwrite할 수 없고, 먼저 erase가 필요.
	#### Bulk erase {toggle="true"}
		- Program unit:
			- NOR: byte 또는 word.
			- NAND: page.
		- Erase unit: **block**.
		- 즉, 작은 page 하나를 다시 쓰려 해도 더 큰 block 단위 erase가 필요.

### Logical View of NAND Flash {toggle="true"}
	#### 구조 {toggle="true"}
		- NAND flash는 여러 block의 모음.
		- 각 block은 여러 page로 구성.
		- Page와 block 크기는 기술 세대에 따라 커지는 경향.
	#### Page layout {toggle="true"}
		- Page는 보통 **data area**와 **spare/OOB area**를 가짐.
		- Spare area는 ECC, metadata, mapping 관련 정보 등에 사용될 수 있음.

### NAND Flash Types {toggle="true"}
	#### Cell당 bit 수 {toggle="true"}
		- **SLC**: Single Level Cell, 1 bit/cell.
		- **MLC**: Multi Level Cell, 보통 2 bits/cell.
		- **TLC**: Triple Level Cell, 3 bits/cell.
		- **QLC**: Quadruple Level Cell, 4 bits/cell.
		- **3D NAND**: cell을 수직 적층해 density를 높임.
	#### Trade-off {toggle="true"}
		- Cell당 bit 수가 늘면 capacity/cost는 좋아지지만, latency와 reliability 측면은 더 어려워짐.

### NAND Applications {toggle="true"}
	#### 사용처 {toggle="true"}
		- USB flash drive(UFD).
		- Flash card: CompactFlash, MMC, SD, Memory Stick 등.
		- Smartphones: eMMC, UFS.
		- SSDs.
		- MP3 player, TV, set-top box, car navigation 등 embedded devices.

### Anatomy of an SSD {toggle="true"}
	#### 내부 구성 {toggle="true"}
		- SSD controller.
		- NAND flash chips.
		- DRAM 또는 SRAM buffer/cache.
		- Host interface logic.
	#### Controller 역할 {toggle="true"}
		- Host의 block read/write 요청을 NAND read/program/erase로 변환.
		- Address mapping, garbage collection, wear leveling, ECC, bad block handling 등을 수행.

### NVMe SSD {toggle="true"}
	#### NVMe 특징 {toggle="true"}
		- PCIe 기반 interface.
		- PCIe Gen 3 기준 lane당 약 1GB/s, 여러 lane 사용 가능.
		- Deep queue: queue당 64K commands, 최대 64K queues.
		- Required command set이 작고 streamlined됨.
		- Command issue는 doorbell register write로 수행.
	#### 의미 {toggle="true"}
		- HDD/SATA 시대보다 병렬성과 queue depth를 훨씬 크게 활용.
		- OS I/O stack과 scheduler도 높은 병렬성을 전제로 단순하고 scalable해야 함.

### HDDs vs. SSDs {toggle="true"}
	#### SSD의 장점 {toggle="true"}
		- 기계적 seek/rotation이 없음.
		- Sequential read/write와 random read 성능이 HDD보다 매우 높음.
		- NVMe SSD는 수 GB/s 수준 sequential bandwidth와 높은 IOPS를 제공.
	#### 남는 차이 {toggle="true"}
		- SSD도 sequential과 random 성능 차이가 완전히 사라지는 것은 아님.
		- Random write는 FTL, garbage collection, write amplification의 영향을 크게 받음.
		- 가격/GB는 HDD가 여전히 유리할 수 있음.

### Flash Translation Layer (FTL) {toggle="true"}
	#### 목적 {toggle="true"}
		- NAND flash를 전통적인 block device처럼 보이게 만드는 software/firmware layer.
		- Host와 file system은 `Read sectors`, `Write sectors` interface를 사용.
		- 내부에서는 NAND의 read/program/erase 제약을 처리.
	#### Mismatch 해결 {toggle="true"}
		- File system은 sector overwrite를 기대.
		- NAND는 in-place overwrite가 불가능.
		- FTL이 logical block address(LBA)를 physical page로 mapping해 새 위치에 write하고 mapping을 갱신.

### Address Mapping {toggle="true"}
	#### Mapping table {toggle="true"}
		- Host가 보는 LBA address space와 실제 NAND physical address를 분리.
		- Write 시 old physical page를 덮어쓰지 않고, 새 free page에 program.
		- Mapping table을 갱신해 이후 read가 새 page를 찾게 함.
	#### Old data invalidation {toggle="true"}
		- Overwrite된 logical page의 기존 physical page는 더 이상 최신 data가 아님.
		- 이런 invalid page들이 쌓이면 garbage collection이 필요.

### Example: Page Mapping {toggle="true"}
	#### 설정 {toggle="true"}
		- Page size = 4KB.
		- Block당 page 수 = 4.
		- Page-level mapping table은 logical page number를 physical page number로 변환.
	#### Read {toggle="true"}
		- Logical page 5를 읽으려면 page map table에서 PPN을 찾고 해당 physical page를 read.
	#### Write sequence {toggle="true"}
		- 새 write는 현재 free physical page에 append하듯 기록.
		- 예: page 9, page 3, page 5 순서로 write.
		- page 5 overwrite 시 새 physical page에 쓰고 mapping을 새 위치로 바꿈.
		- 기존 page 5 physical copy는 invalid가 됨.

### Garbage Collection {toggle="true"}
	#### 왜 필요한가 {toggle="true"}
		- Log-structured write가 계속되면 free page/block이 줄어듦.
		- Invalid page가 많은 block을 회수해 새 write 공간을 만들어야 함.
	#### Page-mapping FTL의 GC 절차 {toggle="true"}
		- Victim block 선택.
		- Victim block 안의 valid page를 free block으로 copy.
		- Mapping table을 새 physical address로 갱신.
		- Victim block을 erase해 free block으로 회수.
		- GC를 위해 최소 하나의 spare/free block을 예약해야 함.

### Over-Provisioning and GC {toggle="true"}
	#### Over-provisioning (OP) {toggle="true"}
		- `OP = Physical Capacity / Logical Capacity - 1`.
		- Host에 노출하지 않는 여분의 flash capacity를 둠.
	#### 효과 {toggle="true"}
		- GC를 background로 미루거나 더 좋은 victim을 선택할 여유가 생김.
		- Random write workload의 IOPS와 latency 안정성에 중요.
		- Sequential write는 invalid page가 덜 섞여 GC 부담이 상대적으로 작을 수 있음.

### Challenges {toggle="true"}
	#### NAND 특성별 대응 {toggle="true"}
		- No in-place update -> address mapping, GC, hot/cold separation.
		- Limited P/E cycles -> wear leveling.
		- Bit errors -> ECC.
		- Bad blocks -> bad block remapping.
		- Read/write disturbance와 retention errors -> background data integrity activity.
		- Multiple planes/dies/channels -> parallelism, prefetching.
		- Slow/power-hungry program/erase -> latency hiding, power throttling.
		- Sudden power failure -> power loss protection.

### OS Implications {toggle="true"}
	#### HDD와 다른 특성 {toggle="true"}
		- 높은 throughput과 낮은 latency.
		- Seek time 없음.
		- In-place update 없음.
		- Read/write access time이 비대칭.
		- Sequential read/write와 random read는 좋지만, random write는 GC/WA 영향으로 나쁠 수 있음.
		- Background GC와 wear leveling이 foreground I/O latency에 영향을 줄 수 있음.
	#### 질문 {toggle="true"}
		- 기존 OS는 HDD 특성에 맞춰 최적화되어 있었음.
		- SSD에서는 partition alignment, scheduler, discard/TRIM, FS layout 등의 재검토가 필요.

### SSD Support in OS and Applications {toggle="true"}
	#### 실무적 지원 {toggle="true"}
		- FS partition을 SSD 내부 layout에 맞춰 align.
		- 4KB 이상 block size 사용.
		- SSD에서는 전통적 defragmentation을 끔.
		- **TRIM**: delete 시 더 이상 필요 없는 logical block을 SSD에 알려 GC를 돕는 명령.
		- 더 단순하고 scalable한 I/O scheduler.
		- Flash-aware file system: Linux/Android의 F2FS 등.
		- Multi-stream interface.
		- User-level storage access: SPDK 등.
		- Fairness, isolation 등 multi-tenant 환경 이슈.

### New NVMe SSD Proposals {toggle="true"}
	#### Conventional SSD {toggle="true"}
		- Host는 block interface를 사용.
		- Data placement와 flash management는 device가 담당.
		- Overwrite 가능하게 보이도록 FTL이 처리.
	#### ZNS / FDP SSD {toggle="true"}
		- Restricted block interface.
		- Host가 data placement나 일부 flash management에 더 관여.
		- Software modification 요구가 크지만, data movement와 device complexity를 줄이는 방향.
	#### KV-SSD / SmartSSD / Computational Storage {toggle="true"}
		- KV-SSD는 key-value interface를 device가 제공.
		- SmartSSD와 computational storage는 storage 가까이 compute capability를 둠.
		- Host CPU utilization, data movement, hardware complexity, software modification 사이 trade-off가 있음.

### Beauty and the Beast {toggle="true"}
	#### Beauty {toggle="true"}
		- 작고, 가볍고, 충격에 강함.
		- 저전력, 저비용, non-volatile.
	#### Beast {toggle="true"}
		- In-place update 불가.
		- Program/erase가 느리고 전력 소모가 큼.
		- Erase unit이 read/write unit보다 큼.
		- Bit error, 제한된 lifetime 등 reliability 문제가 있음.
	#### 결론 {toggle="true"}
		- 성능과 신뢰성을 얻으려면 controller, FTL, OS, application 수준의 software support가 필수.

### Summary {toggle="true"}
	#### SSD 관련 핵심 {toggle="true"}
		- NAND flash는 page program, block erase 구조.
		- FTL은 block interface를 유지하면서 erase-before-write 문제를 mapping과 GC로 숨김.
		- Random write 성능은 GC, over-provisioning, write amplification, wear leveling에 크게 좌우됨.
		- OS는 SSD의 특성을 알고 TRIM, alignment, scheduler, flash-aware FS 등을 지원해야 함.

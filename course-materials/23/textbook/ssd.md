### OSTEP Chapter 44 - Flash-based SSDs {toggle="true"}
	#### 도입 {toggle="true"}
		- SSD는 HDD와 달리 mechanical moving part가 없는 persistent storage.
		- NAND flash는 전원이 꺼져도 data가 남지만, write 전에 더 큰 단위 erase가 필요하고 반복 write로 wear out됨.
		- **CRUX**: erase가 비싸고 수명이 제한된 flash로 어떻게 오래가고 빠른 SSD를 만들 것인가?

### 44.1 Storing a Single Bit {toggle="true"}
	#### Cell당 저장 방식 {toggle="true"}
		- Flash transistor 안의 charge level을 bit 값으로 해석.
		- **SLC**: 1 bit/cell. 성능과 endurance가 좋지만 비쌈.
		- **MLC**: 2 bits/cell.
		- **TLC**: 3 bits/cell.
		- Cell당 더 많은 bit를 저장할수록 density는 좋아지지만 charge level 구분이 어려워져 latency/reliability 부담이 커짐.
	#### 용어 주의 {toggle="true"}
		- Flash에서 말하는 block/page는 disk block, VM page와 크기와 의미가 다를 수 있음.
		- 문맥별 용어를 구분해야 함.

### 44.2 From Bits to Banks/Planes {toggle="true"}
	#### Flash organization {toggle="true"}
		- Flash chip은 bank 또는 plane으로 구성.
		- Plane 안에는 여러 **block(erase block)** 이 있고, block 안에는 여러 **page**가 있음.
		- Block은 보통 128KB 또는 256KB 수준, page는 몇 KB 수준.
	#### 핵심 차이 {toggle="true"}
		- Read/program은 page 단위.
		- Erase는 block 단위.
		- Page 하나를 다시 쓰기 위해 block 전체를 erase해야 한다는 점이 SSD 설계의 중심 문제.

### 44.3 Basic Flash Operations {toggle="true"}
	#### Read {toggle="true"}
		- Page number를 지정해 page를 읽음.
		- 수십 microsecond 수준으로 빠르고, 위치에 따른 seek 비용이 거의 없음.
		- Flash는 disk보다 random read에 훨씬 유리.
	#### Erase {toggle="true"}
		- Page를 program하기 전에 해당 page가 속한 block 전체를 erase.
		- Erase는 block의 내용을 모두 1로 reset하며, 몇 millisecond 수준으로 비쌈.
		- 유효 data가 있으면 erase 전에 다른 곳으로 옮겨야 함.
	#### Program {toggle="true"}
		- Erased page의 일부 1을 0으로 바꿔 원하는 내용을 씀.
		- Read보다 느리고 erase보다 빠름. 대략 수백 microsecond 수준.
		- 이미 program된 page는 다시 program할 수 없고 block erase가 필요.
	#### Page states {toggle="true"}
		- `INVALID`: 초기 상태.
		- `ERASED`: block erase 후 program 가능.
		- `VALID`: page가 program되어 read 가능.
		- 한 번 `VALID`가 되면 다시 쓰려면 block 전체를 erase해야 함.
	#### Detailed example {toggle="true"}
		- 4-page block에서 page 0만 새로 쓰고 싶어도 block 전체 erase가 필요.
		- Erase하면 page 1~3의 기존 valid data도 사라짐.
		- 따라서 live data를 memory나 다른 flash 위치로 먼저 copy해야 함.

### 44.4 Flash Performance and Reliability {toggle="true"}
	#### 성능 특성 {toggle="true"}
		- Read: 가장 빠름.
		- Program: read보다 느림.
		- Erase: 가장 느림.
		- SLC보다 MLC/TLC가 더 느리고 복잡한 경향.
	#### Wear out {toggle="true"}
		- Program/erase cycle을 반복하면 cell에 charge가 누적되어 0/1 구분이 어려워짐.
		- 제조사는 MLC block을 대략 10,000 P/E cycle, SLC를 대략 100,000 P/E cycle 수준으로 rating.
	#### Disturbance {toggle="true"}
		- 특정 page를 read/program할 때 주변 page bit가 뒤집힐 수 있음.
		- Read disturb, program disturb 같은 문제가 있어 ECC와 background integrity 작업이 필요.

### 44.5 From Raw Flash to Flash-Based SSDs {toggle="true"}
	#### Block device abstraction 유지 {toggle="true"}
		- OS/FS는 disk처럼 sector/block read/write interface를 기대.
		- SSD는 내부 NAND 제약을 숨기고 같은 block interface를 제공해야 함.
	#### SSD 구성 {toggle="true"}
		- 여러 flash chips.
		- Volatile memory(SRAM/DRAM): cache, buffer, mapping table.
		- Control logic / flash controller.
	#### FTL {toggle="true"}
		- **Flash Translation Layer**는 logical block read/write를 physical flash read/program/erase로 변환.
		- 목표:
			- 높은 성능: 병렬 chip 활용, write amplification 감소.
			- 높은 신뢰성: wear leveling, disturbance 감소, bad block 처리.
	#### Write amplification {toggle="true"}
		- `FTL이 flash에 실제로 쓴 총 byte / host가 SSD에 쓴 총 byte`.
		- GC, merge, wear leveling 때문에 host write보다 내부 write가 많아질 수 있음.
		- SSD 성능과 수명 모두에 직접 영향을 줌.

### 44.6 FTL Organization: A Bad Approach {toggle="true"}
	#### Direct mapped FTL {toggle="true"}
		- Logical page `N`을 physical page `N`에 직접 mapping.
		- Read는 단순하지만 write가 매우 비쌈.
	#### Write 문제 {toggle="true"}
		- Logical page 하나를 overwrite하려면 해당 block 전체를 read.
		- Block erase.
		- 기존 live page와 새 page를 다시 program.
		- 작은 write 하나가 block-size read-copy-erase-program으로 커져 write amplification이 큼.
	#### Reliability 문제 {toggle="true"}
		- 같은 logical address가 자주 overwrite되면 같은 physical block이 반복 erase/program됨.
		- Workload가 hot spot을 만들면 특정 block이 빨리 wear out.
		- 성능과 수명 모두에서 나쁜 접근.

### 44.7 A Log-Structured FTL {toggle="true"}
	#### 기본 방식 {toggle="true"}
		- Write를 현재 free page의 끝에 append하듯 기록.
		- Logical block address -> physical page address mapping table을 유지.
		- Overwrite는 기존 page를 덮지 않고 새 page에 쓰고 mapping만 갱신.
	#### 장점 {toggle="true"}
		- Direct mapping의 read-modify-erase-program 비용을 피함.
		- Write가 여러 physical block에 분산되어 wear leveling에 유리.
		- Random write를 내부적으로 sequential-ish append로 바꿀 수 있음.
	#### Mapping persistence {toggle="true"}
		- Mapping table은 volatile memory에만 있으면 power loss 시 사라짐.
		- 각 page의 OOB area에 logical address/mapping 정보를 남겨 reboot 시 scan으로 재구성 가능.
		- 큰 SSD 전체 scan은 느리므로 고급 SSD는 mapping checkpoint/logging 기법을 사용.
	#### 단점 {toggle="true"}
		- Overwrite가 old physical page를 garbage로 남김.
		- Garbage collection이 필요.
		- Page-level mapping table은 capacity가 커질수록 memory cost가 큼.

### 44.8 Garbage Collection {toggle="true"}
	#### Garbage 발생 {toggle="true"}
		- Logical block 100이 physical page 0에 있다가 다시 write되면 새 physical page로 이동.
		- Mapping은 새 page를 가리키고, old page는 valid처럼 보일 수 있지만 최신 data가 아닌 garbage.
	#### GC 절차 {toggle="true"}
		- Victim block 선택.
		- Victim block 안의 live page를 read.
		- Live page를 log 끝의 free page에 rewrite.
		- Mapping table 갱신.
		- Victim block erase 후 free block으로 사용.
	#### Live/dead 판단 {toggle="true"}
		- 각 page/block에 logical block 정보가 있어야 함.
		- Mapping table이 현재 그 physical page를 가리키면 live.
		- 더 이상 mapping되지 않으면 dead/garbage.
	#### 좋은 victim {toggle="true"}
		- 모든 page가 dead인 block은 live copy 없이 erase만 하면 됨.
		- Live page가 많을수록 GC write amplification이 커짐.
	#### TRIM {toggle="true"}
		- File system이 delete한 logical block range를 SSD에 알려주는 command.
		- SSD는 해당 mapping을 더 이상 추적하지 않아도 되므로 GC가 쉬워짐.
		- SSD 구현이 host interface에 영향을 준 대표 사례.
	#### Over-provisioning {toggle="true"}
		- Host에 노출하지 않는 추가 flash capacity를 둠.
		- GC를 background로 미루고, 여유 block을 확보하며, write amplification과 latency spike를 줄임.

### 44.9 Mapping Table Size {toggle="true"}
	#### Page-level mapping cost {toggle="true"}
		- 4KB page마다 4B mapping entry가 필요하다고 하면, 1TB SSD에는 약 1GB mapping memory가 필요.
		- 전체 page mapping은 유연하지만 memory cost가 큼.
	#### Block-based mapping {toggle="true"}
		- Physical block 단위로 mapping entry를 두면 memory cost가 page/block 비율만큼 줄어듦.
		- Logical address를 chunk number와 offset으로 나누고, chunk -> physical block start를 mapping.
	#### Small write problem {toggle="true"}
		- Block-based mapping에서 block보다 작은 write가 오면, 기존 block의 live pages를 읽어 새 block에 함께 써야 함.
		- 작은 write가 큰 read-copy-write로 증폭됨.
		- 실제 erase block은 수백 KB 이상일 수 있어 성능 문제가 큼.
	#### Hybrid mapping {toggle="true"}
		- 일부 erased block을 **log block**으로 유지하고, log block에는 page-level mapping을 사용.
		- 나머지 data block은 block-level mapping을 사용.
		- Read 시 먼저 log table을 보고, 없으면 data table을 봄.
	#### Merge operations {toggle="true"}
		- **Switch merge**: log block이 기존 block의 모든 page를 같은 order로 대체하면, block pointer만 바꾸면 됨. 최선의 경우.
		- **Partial merge**: 일부 page만 log block에 있어 나머지 live page를 old block에서 읽어 합쳐야 함.
		- **Full merge**: log block에 여러 logical block group의 page가 섞여 있어 여러 data block을 재구성해야 함. 비용이 가장 큼.
	#### Page mapping plus caching {toggle="true"}
		- Page-level FTL을 유지하되 active mapping만 memory에 cache.
		- Workload locality가 좋으면 낮은 memory cost로 높은 성능 가능.
		- Mapping working set이 cache보다 크면 data access 전 mapping page read가 추가되고, dirty mapping eviction write도 발생.

### 44.10 Wear Leveling {toggle="true"}
	#### 목표 {toggle="true"}
		- 모든 physical block이 비슷한 속도로 P/E cycle을 소비하게 함.
		- 특정 hot block만 빠르게 wear out되는 것을 방지.
	#### Log-structured FTL과 한계 {toggle="true"}
		- Append-style write와 GC는 write load를 어느 정도 분산.
		- 하지만 오래 살아 있는 cold data block은 GC 대상이 되지 않아 erase/program을 거의 겪지 않을 수 있음.
	#### Static wear leveling {toggle="true"}
		- Long-lived live data를 주기적으로 다른 곳으로 옮겨 block을 다시 free pool에 넣음.
		- 수명 균등화에는 좋지만 추가 I/O로 write amplification이 증가.

### 44.11 SSD Performance and Cost {toggle="true"}
	#### Performance {toggle="true"}
		- SSD는 mechanical seek/rotation이 없어 random I/O에서 HDD보다 압도적으로 빠름.
		- Sequential I/O에서는 HDD도 비교적 잘하므로 차이가 random I/O만큼 극단적이지 않음.
		- SSD random write가 예상보다 좋은 이유는 log-structured FTL이 random write를 내부 append로 바꾸기 때문.
		- 그래도 random vs sequential 차이는 남아 있어 FS layout 최적화가 완전히 무의미해지는 것은 아님.
	#### Cost {toggle="true"}
		- SSD는 성능은 좋지만 cost/GB가 HDD보다 높음.
		- 대규모 저장 시스템은 hot data는 SSD, cold data는 HDD에 두는 hybrid design을 사용할 수 있음.

### 44.12 Summary {toggle="true"}
	#### 핵심 메시지 {toggle="true"}
		- NAND flash는 빠른 random read와 non-volatility를 제공하지만 erase-before-write, wear out, disturbance라는 제약이 있음.
		- SSD controller와 FTL은 mapping, log-structured write, GC, wear leveling, ECC 등으로 이 제약을 숨김.
		- FTL 설계는 performance, memory cost, write amplification, reliability 사이 trade-off.
	#### 시험 포인트 {toggle="true"}
		- Page program vs block erase.
		- Direct mapping이 왜 나쁜지.
		- Log-structured FTL과 mapping table.
		- GC 절차와 write amplification.
		- Page/block/hybrid mapping의 trade-off.
		- Wear leveling과 TRIM/over-provisioning의 역할.

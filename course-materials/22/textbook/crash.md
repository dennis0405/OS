### OSTEP Chapter 42 - Crash Consistency: FSCK and Journaling {toggle="true"}
	#### 도입 {toggle="true"}
		- FS metadata와 data는 persistent storage에 남아야 하므로, update 도중 crash가 나도 mount 가능한 상태를 유지해야 함.
		- 여러 on-disk structure를 갱신해야 하는 작업에서 일부 write만 반영되면 crash-consistency 문제가 발생.
		- **CRUX**: 어느 write 사이에서도 crash가 날 수 있을 때, reboot 후 FS image를 어떻게 reasonable한 상태로 유지할 것인가?
	#### 챕터 로드맵 {toggle="true"}
		- 먼저 append 예제로 문제를 구체화.
		- 오래된 접근인 `fsck`를 살펴봄.
		- 이후 write-ahead logging, 즉 journaling을 다룸.

### 42.1 A Detailed Example {toggle="true"}
	#### Workload: append one data block {toggle="true"}
		- 기존 파일에 4KB data block 하나를 append.
		- 초기 inode `I[v1]`:
			- owner/permission.
			- size = 1.
			- pointer[0] = data block 4.
			- 나머지 pointer는 null.
	#### Append 후 필요한 update {toggle="true"}
		- Updated inode `I[v2]`:
			- size = 2.
			- pointer[0] = 4.
			- pointer[1] = 5.
		- Updated data bitmap `B[v2]`: block 5가 allocated임을 표시.
		- New data block `Db`: 사용자 데이터.
	#### 문제의 본질 {toggle="true"}
		- `I[v2]`, `B[v2]`, `Db` 세 block write가 필요.
		- page cache/buffer cache 때문에 write가 지연될 수 있고, crash는 이 write들 사이 어디서든 발생 가능.

### Crash Scenarios {toggle="true"}
	#### One write만 성공 {toggle="true"}
		- `Db`만 성공: 어떤 inode도 가리키지 않고 bitmap도 free라 FS metadata 관점에서는 문제 없음.
		- `I[v2]`만 성공: inode는 block 5를 가리키지만 bitmap은 free. garbage read와 double allocation 위험.
		- `B[v2]`만 성공: bitmap은 allocated라고 하지만 inode pointer가 없음. space leak.
	#### Two writes만 성공 {toggle="true"}
		- `I[v2] + B[v2]`: metadata는 consistent하지만 `Db`가 없으면 block 5는 garbage.
		- `I[v2] + Db`: inode는 data를 가리키지만 bitmap은 free. 이후 double allocation 가능.
		- `B[v2] + Db`: bitmap은 allocated지만 inode가 없음. lost block.
	#### Crash-consistency problem {toggle="true"}
		- inconsistent metadata, space leak, garbage data, duplicate allocation 등 여러 문제가 가능.
		- 이상적으로는 append 전 consistent state에서 append 후 consistent state로 atomic하게 이동해야 하지만, 디스크는 write 하나씩만 commit.

### 42.2 Solution #1: The File System Checker {toggle="true"}
	#### 기본 접근 {toggle="true"}
		- Inconsistency가 생길 수 있음을 허용하고, reboot 시 `fsck`가 검사/수리.
		- FS가 mount되어 사용되기 전에 실행.
		- 목표는 user data 복구가 아니라 **FS metadata 내부 일관성** 확보.
	#### Superblock check {toggle="true"}
		- FS 크기, allocated block 수 등 sanity check.
		- 의심스러운 superblock이면 alternate superblock copy 사용 가능.
	#### Free blocks / bitmap check {toggle="true"}
		- 모든 inode, indirect block, double indirect block 등을 scan해 실제 allocated block set을 계산.
		- 계산한 결과를 기반으로 data bitmap과 inode bitmap을 올바르게 재구성.
		- 보통 bitmap보다 inode pointer 정보를 신뢰.
	#### Inode state check {toggle="true"}
		- allocated inode의 type field가 valid한지 확인.
		- regular file, directory, symbolic link 등으로 해석 불가능하면 inode를 suspect로 보고 clear 가능.
	#### Inode links check {toggle="true"}
		- root부터 directory tree를 scan해 각 inode의 directory reference 수를 다시 계산.
		- inode 안의 link count와 다르면 inode의 count를 수정.
		- allocated inode가 어떤 directory에도 연결되지 않았다면 `/lost+found`로 이동.
	#### Duplicate / bad block check {toggle="true"}
		- 두 inode가 같은 block을 가리키면 duplicate pointer.
		- 상황에 따라 한 inode를 clear하거나 block을 copy해 각 inode가 자기 copy를 갖게 함.
		- partition 범위 밖을 가리키는 bad pointer는 제거.
	#### Directory checks {toggle="true"}
		- `.`와 `..` entry가 올바른지 확인.
		- directory entry가 allocated inode를 가리키는지 확인.
		- directory hierarchy 안에서 directory가 여러 번 link되지 않는지 확인.
	#### 한계 {toggle="true"}
		- FS 구조를 깊게 알아야 해 구현이 복잡.
		- 전체 disk와 directory tree를 scan해야 하므로 큰 volume에서는 매우 느림.
		- 세 block update 실패를 고치기 위해 전체 집을 뒤지는 식의 recovery.

### 42.3 Solution #2: Journaling / Write-Ahead Logging {toggle="true"}
	#### 기본 아이디어 {toggle="true"}
		- 최종 위치를 overwrite하기 전에, 앞으로 할 일을 journal에 먼저 기록.
		- Crash가 update 중에 발생해도 journal을 보고 무엇을 다시 해야 하는지 알 수 있음.
		- Recovery 작업량을 `O(size-of-disk)`에서 `O(size-of-log)`로 줄임.
	#### Ext3 layout {toggle="true"}
		- Ext2의 block group 구조는 대부분 유지.
		- 새로 추가되는 핵심 구조가 **journal**.
		- Journal은 같은 partition 안, 별도 device, 또는 file 형태로 존재 가능.

### Data Journaling {toggle="true"}
	#### Transaction contents {toggle="true"}
		- Append 예제에서 journal에 다음을 씀:
			- `TxB`: transaction begin block. TID와 final address 정보 포함.
			- `I[v2]`, `B[v2]`, `Db`: 실제 새 block contents.
			- `TxE`: transaction end / commit marker.
		- 새 block contents 자체를 journal에 쓰므로 **physical logging**.
		- 반대로 "파일 X에 Db를 append" 같은 의미를 적는 방식은 logical logging.
	#### Checkpoint {toggle="true"}
		- Journal transaction이 안전하게 디스크에 기록된 뒤, `I[v2]`, `B[v2]`, `Db`를 final location에 씀.
		- 이 final-location overwrite를 checkpointing이라고 함.
	#### 단순 protocol {toggle="true"}
		- Journal write: `TxB`, update contents, `TxE`를 log에 씀.
		- Checkpoint: update contents를 final location에 씀.

### Commit Protocol and Write Ordering {toggle="true"}
	#### TxE를 마지막에 쓰는 이유 {toggle="true"}
		- Journal의 모든 block을 한 번에 issue하면 disk 내부 reordering 때문에 `TxE`가 먼저 durable해질 수 있음.
		- 예: `TxB`, `I[v2]`, `B[v2]`, `TxE`는 쓰였지만 `Db`가 garbage인 상태.
		- Recovery는 begin/end TID가 맞으므로 valid transaction으로 착각하고 garbage를 replay할 수 있음.
	#### 안전한 3단계 protocol {toggle="true"}
		- 1. Journal write: `TxB`와 transaction contents를 log에 쓰고 완료를 기다림.
		- 2. Journal commit: `TxE`를 log에 쓰고 완료를 기다림.
		- 3. Checkpoint: update contents를 final location에 씀.
	#### Atomic commit block {toggle="true"}
		- Disk는 보통 512B write에 대해 all-or-nothing atomicity를 보장.
		- `TxE`를 single 512B block으로 만들면 commit marker 자체는 atomic하게 다룰 수 있음.
	#### Write barriers {toggle="true"}
		- Disk write cache가 있으면 "write complete"가 media durable을 뜻하지 않을 수 있음.
		- OS는 ordering을 강제하기 위해 write barrier 또는 flush를 사용.
		- Disk가 barrier를 무시하면 FS consistency protocol이 깨질 수 있음.
	#### Journal checksums {toggle="true"}
		- Transaction contents checksum을 begin/end block에 저장.
		- Recovery 때 checksum mismatch면 partial transaction으로 보고 discard.
		- 전체 transaction을 한 번에 쓰면서도 partial write를 감지할 수 있어 ext4 등에 적용.

### Recovery and Batching {toggle="true"}
	#### Recovery {toggle="true"}
		- Crash가 commit 전이면 pending update를 skip.
		- Commit 후 checkpoint 완료 전이면 journal을 scan해 committed transaction을 replay.
		- Checkpoint 도중 일부 final write가 이미 완료됐어도 redo는 안전. 같은 block을 다시 쓰면 됨.
	#### Batching log updates {toggle="true"}
		- 파일 생성 두 번이 같은 directory와 inode bitmap을 갱신한다면, 각 transaction이 같은 block을 반복해서 journal할 수 있음.
		- Ext3처럼 여러 update를 global transaction에 모아 한 번에 commit하면 중복 journal traffic을 줄일 수 있음.
		- 일반적으로 timeout 후 dirty block set을 transaction으로 commit.

### Making The Log Finite {toggle="true"}
	#### Circular log {toggle="true"}
		- Journal은 유한하므로 계속 append만 하면 가득 참.
		- Checkpoint가 완료된 transaction의 journal space는 free로 표시하고 재사용.
	#### Journal superblock {toggle="true"}
		- 가장 오래된 non-checkpointed transaction과 최신 transaction 등을 기록.
		- Recovery 시 replay할 범위를 줄이고, journal space 재사용을 가능하게 함.
	#### 최종 data journaling protocol {toggle="true"}
		- 1. Journal write.
		- 2. Journal commit.
		- 3. Checkpoint.
		- 4. Free: 나중에 journal superblock을 갱신해 transaction 공간을 free 처리.

### Metadata Journaling / Ordered Journaling {toggle="true"}
	#### Motivation {toggle="true"}
		- Data journaling은 user data를 journal과 final location에 두 번 씀.
		- Sequential write workload에서 write traffic이 거의 두 배가 되어 비쌈.
	#### Metadata-only journal {toggle="true"}
		- Journal에는 `TxB`, `I[v2]`, `B[v2]`, `TxE`처럼 metadata만 기록.
		- User data `Db`는 final location에 한 번만 씀.
	#### Data ordering problem {toggle="true"}
		- `Db`가 쓰이기 전에 `I[v2]`, `B[v2]` metadata transaction이 commit되면, recovery 후 inode가 garbage data를 가리킬 수 있음.
		- 따라서 pointed-to object(data)를 pointer(metadata)보다 먼저 durable하게 해야 함.
	#### Ordered journaling protocol {toggle="true"}
		- 1. Data write: data를 final location에 씀.
		- 2. Journal metadata write: `TxB`와 metadata를 log에 씀.
		- 3. Journal commit: `TxE`를 log에 씀.
		- 4. Checkpoint metadata.
		- 5. Free.
		- 중요한 requirement: data write와 journal metadata write가 완료된 뒤 commit block을 issue.
	#### Ext3 modes {toggle="true"}
		- Data mode: data와 metadata 모두 journal.
		- Ordered mode: metadata만 journal, data는 commit 전에 final location에 씀.
		- Unordered mode: metadata만 journal, data ordering 보장은 약함.

### Tricky Case: Block Reuse {toggle="true"}
	#### 문제 상황 {toggle="true"}
		- Metadata journaling에서는 directory data 같은 metadata block은 journal에 들어감.
		- Directory `foo`의 data block 1000이 journal에 남아 있는 동안 `foo`가 삭제되고, block 1000이 새 file `bar`의 user data로 재사용될 수 있음.
		- Recovery가 오래된 `foo` directory data를 replay하면 `bar`의 user data를 덮어씀.
	#### Revoke record {toggle="true"}
		- Linux ext3는 journal에 revoke record를 추가.
		- 어떤 block의 오래된 journal replay를 금지해야 하는지 기록.
		- Recovery는 먼저 revoke record를 scan하고, revoked block은 replay하지 않음.

### 42.4 Other Approaches {toggle="true"}
	#### Soft Updates {toggle="true"}
		- 모든 write ordering을 정교하게 관리해 on-disk structure가 inconsistent해지지 않도록 함.
		- 예: pointer를 쓰기 전에 pointed-to data를 먼저 씀.
		- Journaling layer보다 FS 구조 지식이 더 많이 필요해 구현이 복잡.
	#### Copy-on-write (COW) {toggle="true"}
		- 기존 block을 in-place overwrite하지 않고 새 위치에 update를 씀.
		- 모든 update가 끝나면 root structure를 새 tree로 바꿈.
		- ZFS, LFS류 설계와 관련.
	#### Backpointer-based consistency (BBC) {toggle="true"}
		- 각 block에 자신을 소유한 metadata로의 back pointer를 둠.
		- Forward pointer와 back pointer가 서로 맞으면 consistent로 판단.
	#### Optimistic crash consistency {toggle="true"}
		- 가능한 write를 많이 병렬 issue하고 checksum 등으로 inconsistency를 detect.
		- 일부 workload에서 큰 성능 개선 가능하지만 disk interface 요구가 더 복잡.

### 42.5 Summary {toggle="true"}
	#### 핵심 메시지 {toggle="true"}
		- Crash consistency는 persistent data structure update의 핵심 문제.
		- `fsck`는 전체 scan으로 consistency를 회복하지만 큰 volume에서는 너무 느림.
		- Journaling은 정상 경로에 write overhead를 추가하는 대신 recovery를 journal scan으로 제한.
		- 가장 흔한 형태는 **ordered metadata journaling**.
	#### 시험 포인트 {toggle="true"}
		- Append 예제의 3개 write와 6개 partial-write scenario.
		- `fsck`가 trust하는 정보와 고칠 수 없는 data correctness 문제.
		- `TxB`/contents/`TxE`, checkpoint, redo recovery.
		- Metadata journaling에서 data-before-metadata ordering이 필요한 이유.
		- Block reuse와 revoke record.

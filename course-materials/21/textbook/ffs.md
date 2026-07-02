### OSTEP Chapter 41 - Locality and The Fast File System {toggle="true"}
	#### 도입 {toggle="true"}
		- 초기 UNIX FS는 `S | Inodes | Data` 형태의 단순한 on-disk layout을 사용.
		- Superblock은 FS 전체 크기, inode 개수, free block list head 등을 담음.
		- 단순성은 장점이었지만, 디스크의 seek/rotation 비용을 고려하지 않아 성능이 급격히 나빠짐.
		- **CRUX**: on-disk data를 어떻게 조직해야 성능이 좋아지는가? 어떤 allocation policy가 disk-aware layout을 가능하게 하는가?

### 41.1 The Problem: Poor Performance {toggle="true"}
	#### 기존 UNIX FS의 병목 {toggle="true"}
		- 측정 결과, 시간이 지나면 전체 disk bandwidth의 **약 2%** 만 활용할 정도로 성능이 나빠짐.
		- 파일의 data block이 inode와 멀리 떨어져 있어, inode read 후 data read 시 긴 seek가 발생.
		- free list 기반 allocation은 시간이 지날수록 free space를 잘게 쪼개 파일을 흩어 놓음.
	#### Fragmentation 예시 {toggle="true"}
		- 처음 배치: `A1 A2 B1 B2 C1 C2 D1 D2`.
		- `B`, `D` 삭제 후 free space는 두 개의 2-block 구간으로 쪼개짐.
		- 4-block 파일 `E`를 만들면 `E1 E2`와 `E3 E4`가 떨어져 배치되어 sequential read도 seek를 필요로 함.
	#### 작은 block size 문제 {toggle="true"}
		- 512B block은 내부 단편화를 줄이지만, transfer 하나당 positioning overhead가 커짐.
		- 큰 파일 sequential transfer에서는 더 큰 block이 유리.

### 41.2 FFS: Disk Awareness Is The Solution {toggle="true"}
	#### 같은 인터페이스, 다른 내부 구현 {toggle="true"}
		- FFS는 `open()`, `read()`, `write()`, `close()` 등 기존 API를 그대로 유지.
		- 내부 layout과 allocation policy를 disk-aware하게 바꿈.
		- 이 패턴은 이후 많은 FS의 기본 전략이 됨: application compatibility는 유지하고 내부 구현으로 성능/신뢰성을 개선.

### 41.3 Organizing Structure: The Cylinder Group {toggle="true"}
	#### Cylinder group {toggle="true"}
		- 같은 반지름의 track 묶음을 cylinder라고 하고, FFS는 여러 consecutive cylinder를 하나의 cylinder group으로 묶음.
		- 같은 group 안에 관련 파일들을 두면 긴 seek를 피할 수 있음.
	#### Block group {toggle="true"}
		- 현대 디스크는 실제 cylinder geometry를 노출하지 않으므로, ext2/3/4는 논리 block 주소 공간의 연속 구간인 **block group**을 사용.
		- 이름은 달라도 목적은 동일: locality를 위한 지역 단위.
	#### Group 안의 구조 {toggle="true"}
		- 각 group은 다음을 포함:
			- `S`: superblock copy.
			- `ib`: inode bitmap.
			- `db`: data bitmap.
			- inode region.
			- data block region.
		- Superblock 복제는 mount 가능성을 높이는 reliability 장치.
		- Bitmap은 큰 free chunk를 찾기 쉬워 free list보다 fragmentation 제어에 유리.
	#### ASIDE - File creation cost {toggle="true"}
		- `/foo/bar.txt` 같은 1-block 파일 생성에도 여러 구조가 바뀜.
		- 새 file inode와 inode bitmap, file data block과 data bitmap이 필요.
		- parent directory `foo`에 directory entry를 추가하고, `foo`의 inode도 size/mtime 등을 갱신.
		- 작은 파일 하나 생성도 metadata/data 여러 block write를 유발함.

### 41.4 Policies: How To Allocate Files and Directories {toggle="true"}
	#### 기본 원칙 {toggle="true"}
		- **Keep related stuff together**.
		- 반대로 unrelated stuff는 멀리 둬 특정 group이 한 종류의 데이터로 가득 차는 것을 방지.
	#### Directory placement {toggle="true"}
		- allocated directory 수가 적고 free inode가 많은 group을 찾아 directory inode/data를 배치.
		- directory가 균형 있게 퍼져야 이후 각 directory 아래 파일도 가까이 배치할 공간이 생김.
	#### File placement {toggle="true"}
		- 파일 data block은 가능하면 그 파일 inode와 같은 group에 둠.
		- 같은 directory의 파일들도 같은 group에 둠.
		- 예: `/a/c`, `/a/d`, `/a/e`는 같은 group, `/b/f`는 `/b`와 가까운 다른 group.
	#### 단순 inode 분산 정책과 비교 {toggle="true"}
		- inode를 group마다 균등 분산하면 각 파일의 inode와 data는 가까울 수 있음.
		- 하지만 같은 directory의 파일들이 여러 group에 흩어져 namespace locality를 잃음.
		- FFS는 directory 단위 locality를 더 중요하게 봄.

### 41.5 Measuring File Locality {toggle="true"}
	#### Directory-tree distance metric {toggle="true"}
		- 연속된 file open 사이의 거리 측정:
			- 같은 파일: distance 0.
			- 같은 directory의 다른 파일: distance 1.
			- 공통 ancestor까지 두 단계 올라가야 하면 distance 2.
	#### SEER trace 결과 {toggle="true"}
		- 약 7%는 직전과 같은 파일 재접근.
		- 약 40%는 같은 파일 또는 같은 directory 파일 접근.
		- 추가로 약 25%는 distance 2 수준의 locality.
	#### 해석 {toggle="true"}
		- 같은 directory 안의 파일들이 함께 접근된다는 FFS의 가정은 실제 trace에서도 어느 정도 맞음.
		- 단, `proj/src/foo.c`와 `proj/obj/foo.o`처럼 sibling directory 사이 locality는 FFS 정책만으로 완전히 포착하지 못함.

### 41.6 The Large-File Exception {toggle="true"}
	#### 문제 {toggle="true"}
		- 큰 파일을 inode가 있는 group에 계속 배치하면 group 하나를 거의 다 채움.
		- 이후 같은 directory의 다른 파일을 같은 group에 배치할 수 없어 locality가 깨짐.
	#### 해결 {toggle="true"}
		- 큰 파일은 일정 block 수 이후 다른 group으로 옮겨 chunk 단위로 분산.
		- 첫 chunk는 inode와 같은 group에 두고, 이후 chunk는 다른 group에 둠.
	#### Amortization {toggle="true"}
		- 파일을 분산하면 sequential access에서 seek가 생기지만, chunk가 충분히 크면 seek 비용을 data transfer 시간으로 amortize 가능.
		- 예: positioning time 10ms, transfer rate 40MB/s이면 10ms 동안 약 **409.6KB** 전송.
		- 50% peak bandwidth를 원하면 chunk가 약 409.6KB면 되고, 90%는 약 3.6MB 수준이 필요.
	#### FFS의 실제 선택 {toggle="true"}
		- inode 구조를 기준으로 첫 12 direct block은 같은 group에 둠.
		- 이후 indirect block 하나가 가리키는 block들은 다른 group에 둠.
		- 4KB block, 32-bit address이면 indirect block 하나가 1024개 block을 가리키므로 약 **4MB chunk** 단위가 됨.

### 41.7 A Few Other Things About FFS {toggle="true"}
	#### Fragments / sub-blocks {toggle="true"}
		- 4KB block은 throughput에는 좋지만 작은 파일에는 공간 낭비가 큼.
		- FFS는 512B sub-block(fragment)을 도입해 작은 파일이 4KB 전체를 차지하지 않게 함.
		- 파일이 커져 4KB가 되면 fragment들을 full block으로 복사하고 fragment를 회수.
	#### libc buffering {toggle="true"}
		- fragment에서 full block으로 복사하는 과정은 비쌀 수 있음.
		- libc가 write를 버퍼링해 4KB 단위로 내보내도록 하여 fragment path를 자주 피함.
	#### Parameterized placement {toggle="true"}
		- 당시 디스크는 host가 low-level 제어를 많이 했기 때문에, 연속 sector를 그대로 읽으면 다음 block이 이미 head 아래를 지나갈 수 있었음.
		- FFS는 disk parameter를 기반으로 block을 일부 건너뛰어 배치해 rotation miss를 줄임.
		- 현대 디스크는 track buffer와 내부 스케줄링이 있어 FS가 이런 세부 geometry까지 직접 다루는 일은 줄어듦.
	#### Usability features {toggle="true"}
		- Long file names.
		- Symbolic links: directory나 다른 volume의 파일도 path alias로 가리킬 수 있음.
		- Atomic `rename()`: 파일 이름 변경을 crash/동시성 관점에서 더 안전하고 유용하게 만듦.

### 41.8 Summary {toggle="true"}
	#### 핵심 메시지 {toggle="true"}
		- FFS의 역사적 의미는 "디스크를 디스크답게 다루라"는 원칙을 FS 설계에 정착시킨 것.
		- Cylinder/block group과 allocation heuristic으로 locality를 이용.
		- Ext2/3 같은 이후 FS는 FFS의 직접적 영향을 받음.
	#### 시험 포인트 {toggle="true"}
		- 기존 UNIX FS가 느린 이유: fragmentation, inode-data distance, 512B block.
		- FFS의 해결책: group-local layout, bitmap, locality-aware allocation.
		- Large-file exception의 이유와 amortization 계산.
		- Fragment와 large block size의 trade-off.

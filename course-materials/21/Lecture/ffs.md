### Fast File System (FFS) {toggle="true"}
	#### 배경 {toggle="true"}
		- FFS는 **디스크 특성을 고려한 최초의 대표적 파일 시스템**.
		- 기존 UNIX FS의 사용자 인터페이스(`open`, `read`, `write`, `close` 등)는 유지하고, 내부 배치와 할당 정책을 바꿔 성능을 끌어올림.
		- 핵심 아이디어: 관련 있는 metadata/data를 **가까운 cylinder 또는 block group**에 배치해 seek를 줄임.

### The Original Unix FS {toggle="true"}
	#### On-disk layout {toggle="true"}
		- **Super block**: FS 전체 정보, inode/data block free list의 head 등을 저장.
		- **Inode list**: 동일한 크기의 inode들이 연속적으로 저장됨. inode number는 inode list의 index.
		- **Data blocks**: 대부분의 디스크 공간. 하나의 data block은 한 파일에만 속함.
	#### 장점과 한계 {toggle="true"}
		- 장점: 구조가 매우 단순하고 file/directory abstraction을 제공.
		- 한계: 디스크를 거의 random-access memory처럼 취급해, seek/rotation 비용을 고려하지 않음.

### FFS: Motivation {toggle="true"}
	#### 기존 UNIX FS 성능 문제 {toggle="true"}
		- 70년대 UNIX FS는 단순했지만 **최대 디스크 대역폭의 약 2%** 수준까지 성능이 떨어짐.
		- BSD UNIX 그룹(McKusick, Joy, Leffler, Fabry)이 FFS를 설계.
		- 목표: 같은 FS API를 유지하면서 내부 구현만 바꿔 성능과 응답 시간을 개선.
	#### Disk-awareness {toggle="true"}
		- 관련된 파일, 디렉터리, inode, data block을 가까운 위치에 배치.
		- 긴 seek를 줄이고, 순차 접근에서 디스크 대역폭을 더 잘 활용.

### Unix FS: Problems {toggle="true"}
	#### Fragmentation {toggle="true"}
		- FS가 오래 사용될수록 free list가 디스크 전역에 흩어짐.
		- 파일의 논리적으로 연속된 block이 물리적으로 멀리 떨어져 sequential read/write 성능이 크게 나빠짐.
	#### Metadata와 data의 거리 {toggle="true"}
		- inode list가 디스크 앞쪽에 몰려 있고 data block은 뒤쪽에 있으므로, inode를 읽은 뒤 data를 읽을 때 긴 seek가 발생.
		- pathname traversal이나 directory 조작에서도 inode와 data 사이 이동이 반복됨.
	#### Directory locality 부족 {toggle="true"}
		- 같은 directory 안의 파일들이 연속된 inode slot이나 가까운 data block에 배치된다는 보장이 없음.
		- 함께 접근될 가능성이 큰 파일들이 물리적으로 멀어짐.
	#### 작은 block size {toggle="true"}
		- 기존 block size는 512B.
		- internal fragmentation은 줄지만, 큰 파일 전송에는 block마다 overhead가 커져 throughput이 낮음.

### Bitmaps {toggle="true"}
	#### Free list 대신 bitmap {toggle="true"}
		- 각 inode/data block에 대응하는 bit로 free/in-use 상태를 표시.
		- free list보다 전역 상태를 보기 쉽고, 연속된 free block을 찾기 쉬움.
		- 결과적으로 파일 fragmentation을 줄이는 데 도움.
	#### 구조 {toggle="true"}
		- 각 group 안에 **inode bitmap (IB)** 과 **data bitmap (DB)** 을 둠.
		- bitmap은 allocation policy가 "가까운 free space"를 찾을 수 있게 해주는 핵심 자료구조.

### Cylinder Groups {toggle="true"}
	#### 개념 {toggle="true"}
		- 디스크를 여러 **cylinder group**으로 나눔.
		- 한 cylinder group 안에 superblock copy, inode bitmap, data bitmap, inode region, data region을 모두 배치.
	#### 현대적 변형 {toggle="true"}
		- 현대 디스크는 실제 geometry를 OS에 노출하지 않음.
		- 그래서 Linux Ext2/3/4 같은 현대 FS는 논리 주소 공간을 연속 구간으로 나눈 **block group**을 사용.

### On-Disk Layout {toggle="true"}
	#### Group-local structures {toggle="true"}
		- 각 group은 작은 파일 시스템처럼 동작:
			- replicated **super block (S)**.
			- **inode bitmap (IB)**.
			- **data bitmap (DB)**.
			- **inodes**.
			- **data blocks**.
	#### Replicated superblock {toggle="true"}
		- mount에 필요한 superblock이 손상될 수 있으므로 여러 group에 복제본을 둠.
		- reliability를 위한 구조적 중복.
	#### Larger block size {toggle="true"}
		- FFS는 block size를 4KB 수준으로 키워 sequential throughput을 개선.
		- 단, 작은 파일 공간 낭비 문제는 fragment 기능으로 완화.

### Allocation Policies {toggle="true"}
	#### 기본 원칙 {toggle="true"}
		- **Keep related stuff together**.
		- 관련 없는 것은 서로 다른 group으로 분산해 한 group이 빨리 가득 차지 않게 함.
	#### Directory allocation {toggle="true"}
		- 새 directory는 **allocated directory 수가 적고 free inode가 많은 group**에 배치.
		- directory를 여러 group에 균형 있게 분산해 이후 파일 생성 여지를 남김.
	#### File allocation {toggle="true"}
		- 같은 directory 안의 파일들은 directory가 있는 group에 배치하려고 함.
		- 파일의 data block은 그 파일의 inode와 같은 group에 배치하려고 함.
		- 이유: 파일 open/read 시 inode와 data 사이 seek를 줄이고, 같은 directory 파일들의 namespace locality를 활용.
	#### Large file exception {toggle="true"}
		- 큰 파일 하나가 특정 group을 모두 채우면, 이후 관련 파일을 같은 group에 둘 공간이 사라짐.
		- 따라서 큰 파일은 일정 chunk 단위로 여러 cylinder group에 분산.
		- chunk를 충분히 크게 잡으면 seek overhead를 전송량으로 amortize할 수 있음.

### Other Features {toggle="true"}
	#### Fragments {toggle="true"}
		- 작은 파일의 internal fragmentation을 줄이기 위해 4KB block을 2/4/8개의 fragment로 쪼개 사용 가능.
		- block map은 fragment 단위 allocation도 관리.
	#### File system parameterization {toggle="true"}
		- 당시 디스크 특성에 맞춰 다음 block이 disk head 아래에 올 타이밍을 계산.
		- 연속 block을 물리적으로 바로 붙이지 않고 일부 block을 skip해 rotation delay를 줄임.
	#### Usability features {toggle="true"}
		- Free space reserve.
		- Long file names.
		- Atomic `rename()`.
		- Symbolic links.

### Summary {toggle="true"}
	#### FFS의 핵심 {toggle="true"}
		- 최초의 disk-aware file system.
		- Cylinder/block groups, bitmaps, replicated superblocks, larger blocks, smart allocation policies.
		- 기존 UNIX FS보다 inode/data locality와 directory locality를 크게 개선.
	#### 성능과 영향 {toggle="true"}
		- FFS는 대략 **14% ~ 47%** 의 disk bandwidth를 달성.
		- 기존 UNIX FS는 약 **3% ~ 5%** 수준으로 요약됨.
		- FS가 거의 가득 차면 throughput은 절반 수준까지 악화 가능.
		- Ext2/3/4 등 현대 FS 설계에 큰 영향을 줌.

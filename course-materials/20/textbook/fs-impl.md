### OSTEP Chapter 40 — File System Implementation {toggle="true"}
	#### 도입 {toggle="true"}
		- 본 챕터는 **vsfs** (Very Simple File System) 라는 단순한 FS를 통해 on-disk 구조·접근 방식·정책의 기초를 익힘.
		- FS는 **순수 소프트웨어** — CPU나 메모리 가상화처럼 하드웨어 기능을 추가하지 않지만, 디바이스 특성에 맞춰야 잘 동작.
		- 실제 FS의 다양성은 큼: AFS, ZFS, XFS, ext2/3/4, FAT, NTFS, F2FS 등.
		- **CRUX**: 단순한 FS를 어떻게 만들까? 디스크엔 어떤 구조가 필요하고 무엇을 추적해야 하며 어떻게 접근할까?

### 40.1 The Way To Think {toggle="true"}
	#### 두 가지 사고 축 {toggle="true"}
		- **Data structures**: FS가 자기 data/metadata를 조직하는 **on-disk 구조**. vsfs는 단순 배열류, XFS 등은 tree-based.
		- **Access methods**: process가 `open()`/`read()`/`write()`를 호출했을 때 어떤 구조를 읽고/쓰는지, 얼마나 효율적인지.
	#### ASIDE — Mental models of file systems {toggle="true"}
		- 시스템을 배울 때 진짜로 만들어야 하는 것은 **mental model**.
		- "프로세스가 파일을 열면 어떤 on-disk 구조가 만져지는가?" 같은 질문에 답할 수 있도록 추상화 수준의 이해를 키울 것.

### 40.2 Overall Organization (vsfs layout) {toggle="true"}
	#### 가정 {toggle="true"}
		- block size = **4KB**, 디스크는 64 block의 작은 파티션.
	#### Region 구성 (단계적 누적) {toggle="true"}
		- (1) **Data region**: 대부분의 블록 — 예제에서는 마지막 56블록을 `D`로 채움.
		- (2) **Inode table**: 5블록(`I`) 예약 → 256B/inode이면 4KB block당 16 inode → **총 80 inode = 최대 파일 수**.
		- (3) **Allocation structures (bitmaps)**:
			- **inode bitmap (i)** + **data bitmap (d)** — 각 비트 = free(0)/in-use(1).
			- 한 4KB bitmap이면 32K 객체까지 추적 가능 (vsfs엔 과하지만 단순화를 위해 한 블록씩).
		- (4) **Superblock (S)**: FS 타입, block 수, inode 수, inode table 시작 위치 등 + magic number.
	#### Mount 절차 {toggle="true"}
		- OS는 mount 시 **superblock부터** 읽어 파라미터를 초기화하고 트리에 attach.

### 40.3 File Organization: The Inode {toggle="true"}
	#### Inode = index node {toggle="true"}
		- inode number(**i-number**) = 파일의 low-level name.
		- 주어진 i-number로 **on-disk 위치를 산술 계산** 가능.
	#### vsfs에서 inode 위치 계산 (예: inode #32) {toggle="true"}
		- 가정: Super(0KB) / i-bmap(4KB) / d-bmap(8KB) / inode region 시작 = 12KB.
		- byte offset = `32 · sizeof(inode_t) = 8192` → on-disk byte = `12KB + 8KB = 20KB`.
		- sector(=512B) 단위 주소 = `20×1024 / 512 = 40`.
		- 일반식:
			- ```
			  blk    = (inumber * sizeof(inode_t)) / blockSize;
			  sector = ((blk * blockSize) + inodeStartAddr) / sectorSize;
			  ```
	#### Ext2 inode 필드 예 (Figure 40.1, 단순화) {toggle="true"}
		- `mode`(2), `uid`(2), `size`(4), `time`(4), `ctime`(4), `mtime`(4), `dtime`(4), `gid`(2), `links_count`(2), `blocks`(4), `flags`(4), `osd1`(4), `block`(60: 15개의 disk pointer), `generation`(4, NFS용), `file_acl`(4), `dir_acl`(4).
		- 파일 type 자체는 ext2에서 directory entry에 보관 — inode가 아님.
	#### Multi-level index {toggle="true"}
		- **Direct pointer**만 두면 큰 파일 표현 불가.
		- **Indirect pointer**: 데이터가 아니라 *더 많은 포인터*를 담은 블록을 가리킴.
		- 4KB block + 4B 주소 → 1024 포인터 → max = `(12 + 1024) × 4KB ≈ 4144KB`.
		- **Double indirect**: `+1024² × 4KB` → 4GB 초과.
		- **Triple indirect**까지 도입 → 더 큰 파일 지원.
		- 사용 예: Linux ext2/3, NetApp WAFL, 원조 UNIX FS.
		- 비대칭 트리 형태(direct가 많고 indirect는 한두 개)는 **"대부분의 파일은 작다"** 는 관찰 (Agrawal 2007) 을 반영.
	#### TIP — Extent-based approaches {toggle="true"}
		- Extent = `<disk pointer, length>` 한 쌍 — 파일을 소수의 extent들로 표현 (XFS, ext4).
		- 장점: metadata 컴팩트.
		- 단점: contiguous 빈 공간이 있어야 잘 동작 (free space 여유 시 유리).
		- 포인터 기반은 유연하나 metadata 비대 — trade-off.
	#### 파일 크기 통계 (Figure 40.2 요약) {toggle="true"}
		- Most files are **small** (~2KB가 가장 흔함).
		- Average file size는 증가 중 (~200KB).
		- Most bytes는 **소수의 큰 파일**에 몰림.
		- FS는 파일 수가 많음 (평균 ~100K).
		- FS는 대략 **반쯤 차 있음** (~50% full).
		- Directories는 보통 작음 (entry 20개 이하가 대다수).

### 40.4 Directory Organization {toggle="true"}
	#### 기본 구조 {toggle="true"}
		- Directory = `(entry name, inode number)` 쌍의 리스트.
		- 가변 길이 이름이라면 **string length**도 함께 저장.
	#### 예제 (dir의 inode=5, foo=12, bar=13, foobar_is_a_pretty_longname=24) {toggle="true"}
		- ```
		  inum | reclen | strlen | name
		    5  |   12   |   2    | .
		    2  |   12   |   3    | ..
		   12  |   12   |   4    | foo
		   13  |   12   |   4    | bar
		   24  |   36   |  28    | foobar_is_a_pretty_longname
		  ```
		- `.` = 자기 자신, `..` = 부모.
		- 삭제된 entry는 **reserved inum (예: 0)** 으로 표시 — `record length` 덕에 새 entry가 빈자리를 재사용 가능.
	#### 저장 위치 {toggle="true"}
		- Directory도 inode를 갖고, type 필드에 "directory"로 표시 → 그 inode가 가리키는 **data block**에 entry들이 들어감.
		- 즉, on-disk structure는 일반 파일과 동일.
	#### 다른 자료구조 가능성 {toggle="true"}
		- linear list는 한 가지일 뿐. XFS는 디렉터리를 **B-tree** 로 두어 create 시 이름 중복 검사가 빠름.
	#### ASIDE — Linked-based approaches & FAT {toggle="true"}
		- inode에 포인터 하나만 두고, 블록 끝마다 next pointer를 두는 linked-list 방식.
		- 그러면 random access가 느림 → **next pointer를 in-memory 테이블**로 따로 모음.
		- 이 테이블이 바로 **File Allocation Table (FAT)** — NTFS 이전 Windows FS의 기반.
		- FAT는 inode 개념이 없고, directory entry가 metadata + 첫 블록 주소를 직접 가짐 → **hard link 불가**.

### 40.5 Free Space Management {toggle="true"}
	#### vsfs의 방식 — 두 개의 bitmap {toggle="true"}
		- 파일 생성 시: inode bitmap에서 free inode 찾아 1로 표시, on-disk bitmap을 갱신.
		- data block 할당 시에도 동일.
	#### Pre-allocation heuristic {toggle="true"}
		- ext2/3 등은 새 파일에 데이터 블록을 줄 때 **연속된 free block 시퀀스 (예: 8개)** 를 찾아 통째로 잡음 → 후속 sequential write 시 layout이 연속적이어서 성능↑.
	#### ASIDE — Free space management 일반론 {toggle="true"}
		- **Free list** (super block이 첫 free block을 가리키고 그 안에 next pointer) — 옛 방식.
		- **B-tree** (XFS) — free 영역을 컴팩트하게 표현.
		- 자료구조 선택은 time/space trade-off.

### 40.6 Access Paths: Reading and Writing {toggle="true"}
	#### 공통 가정 {toggle="true"}
		- 이미 mount 되어 **superblock은 메모리에 있음**. 나머지(inode, directory)는 디스크에 있음.
	#### Reading `/foo/bar` (12KB = 3 block) (Figure 40.3) {toggle="true"}
		- `open()`:
			- root inode(=2, well-known) **read** → root data **read** (→ `foo`의 inum 획득).
			- foo inode **read** → foo data **read** (→ `bar`의 inum).
			- bar inode **read** → permission check, per-process open file table에 fd 등록.
		- 각 `read()`:
			- bar inode **read** (해당 offset의 block 위치 찾기).
			- bar data[i] **read**.
			- bar inode **write** (last-access time 갱신).
		- 관찰:
			- I/O 양은 **pathname 길이에 비례** (디렉터리마다 inode+data).
			- 큰 디렉터리면 data block을 여러 개 읽어야 entry를 찾음.
	#### ASIDE — Reads don't access allocation structures {toggle="true"}
		- 흔한 오해: read에도 bitmap을 본다고 생각하기 쉬움. **사실은 bitmap은 할당이 필요한 경우에만 접근**.
		- inode/dir/indirect block만으로 read 경로 정보는 충분.
	#### Writing — `create(/foo/bar)` 후 3 block write (Figure 40.4) {toggle="true"}
		- `create(/foo/bar)`: 약 **10 I/O** 발생.
			- root inode **read** → root data **read** → foo inode **read** → foo data **read** (entry 추가 위치 찾기).
			- inode bitmap **read → write** (free inode 할당).
			- 새 bar inode **write** (초기화).
			- foo data **write** (디렉터리에 새 entry).
			- foo inode **read/write** (size/mtime 갱신).
			- 새 bar inode **read** — *왜?* inode는 작아서 4KB block 안에 16개가 함께 있음 → 같은 block의 다른 inode를 보존하려면 **read-modify-write**.
		- 각 allocating `write()`: **5 I/O**.
			- data bitmap **read → write**.
			- bar inode **read → write** (새 포인터 기록).
			- bar data[i] **write**.
	#### 결론 — CRUX: I/O 비용 줄이기 {toggle="true"}
		- 단순한 open/read/write 한 번에도 디스크 전반에 흩어진 수많은 I/O 발생 → 캐싱/버퍼링이 필수 (§40.7).

### 40.7 Caching and Buffering {toggle="true"}
	#### Read 캐시 {toggle="true"}
		- 캐시 없으면 path 한 계층당 최소 2 read — `/1/2/3/.../100/file.txt`이면 수백 read.
		- 초기 FS는 **고정 크기 cache** (보통 부팅 시 메모리의 ~10% 예약) + LRU 등으로 운영.
		- → **static partitioning** 이라 낭비 가능.
	#### 현대의 unified page cache {toggle="true"}
		- 많은 OS는 **VM 페이지와 FS 페이지를 통합한 page cache** 채택 (Silvers, NetBSD UBC, 2000).
		- 동적으로 메모리를 VM/FS 사이에 재분배 → 활용도 ↑.
	#### TIP — Static vs Dynamic partitioning {toggle="true"}
		- Static: 예측 가능, 구현 단순; 자원 낭비 가능.
		- Dynamic: 활용도 ↑; 구현 복잡, 한 user가 자원을 잡으면 회수 지연.
		- 정답은 없음 — 상황에 맞는 선택이 핵심.
	#### Write buffering의 이점 {toggle="true"}
		- **Batching**: 같은 metadata를 짧은 시간에 두 번 갱신하면 한 번의 write로 묶을 수 있음.
		- **Scheduling**: 모인 write를 효율적인 순서로 디스크에 보냄.
		- **Avoidance**: create 직후 delete된 파일은 디스크에 굳이 쓰지 않음 → 게으름이 미덕.
		- 비용: crash 시 5~30초 어치 손실 위험.
	#### Bypass 수단 {toggle="true"}
		- DB 같은 응용은 **`fsync()`**, **direct I/O**, **raw disk interface** 로 캐시를 우회.
	#### TIP — Durability vs Performance trade-off {toggle="true"}
		- 즉시 durable하려면 commit cost로 느려지고, buffering하면 빠르지만 crash 손실 위험.
		- 응용이 요구하는 신뢰성에 맞춰 선택할 것 (브라우저 다운로드 vs 은행 거래).

### 40.8 Summary {toggle="true"}
	#### 핵심 메시지 {toggle="true"}
		- FS의 뼈대: **inode** (per-file metadata) + **directory** (name → inode-number 매핑) + **bitmap** (free space 추적).
		- FS 설계는 자유도가 매우 큼 — 이후 챕터들은 각자 다른 측면을 최적화하는 실제 FS 사례를 다룸.
		- 정책 결정도 많음 (예: 새 파일을 디스크 어디에 둘 것인가) — 이후 챕터의 주제.

### 참고 문헌 (선별) {toggle="true"}
	#### 인용 논문/자료 {toggle="true"}
		- [A+07] Agrawal et al., *A Five-Year Study of File-System Metadata*, FAST '07 — 파일 시스템 실측 통계의 고전.
		- [B07] Bonwick & Moore, *ZFS: The Last Word in File Systems*.
		- [B02] Brouwer, *The FAT File System*.
		- [C94] Custer, *Inside the Windows NT File System*.
		- [H+88] Howard et al., *Scale and Performance in a Distributed File System* — AFS.
		- [P09] Poirier, *The Second Extended File System: Internal Layout* — ext2 디테일.
		- [RT74] Ritchie & Thompson, *The UNIX Time-Sharing System* — 원조 UNIX.
		- [S00] Silvers, *UBC: Unified I/O and Memory Caching for NetBSD*.
		- [S+96] Sweeney et al., *Scalability in the XFS File System*.

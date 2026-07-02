### Implementing a File System {toggle="true"}
	#### 두 가지 큰 축 {toggle="true"}
		- **On-disk structures**: 파일과 디렉터리, 그리고 각종 metadata를 디스크 위에 어떻게 표현/관리할 것인가.
		- **Access methods**: `open()`, `read()`, `write()`, `close()` 등 FS API가 호출됐을 때 디스크 상의 구조들에 어떤 순서로 접근하는가.

### VSFS: Data Blocks {toggle="true"}
	#### "Very Simple File System"이라는 케이스 스터디 {toggle="true"}
		- 디스크를 **고정 크기 블록** (예: 4KB)으로 나눔. block size는 sector size의 배수.
		- 디스크의 **대부분 블록은 user data 저장용** — *data region*.
		- 작은 일부분만 FS metadata에 예약.
	#### 64-block 예제 {toggle="true"}
		- block 0~7은 metadata에, 8~63은 data region (`D`)에 사용 — 그림은 32블록씩 2줄로 표현.

### VSFS: Inodes {toggle="true"}
	#### Inode table {toggle="true"}
		- 각 **inode**는 파일 metadata를 보관 — 크기는 고정(보통 128B~256B).
		- 256B/inode이면 **4KB block에 inode 16개**.
		- 5개 블록 → **총 80 inode = 최대 파일 수**.
	#### Layout (예제) {toggle="true"}
		- block 3~7이 inode table — 각 블록은 `inode 16..19`, `inode 20..23`, ... 식으로 16개씩 담음.

### VSFS: Bitmaps {toggle="true"}
	#### Data bitmap & Inode bitmap {toggle="true"}
		- 각 비트가 대응 block/inode가 **free(0) / in-use(1)** 인지 표시.
		- 하나의 4KB bitmap block은 최대 **4096 × 8 = 32K 개** 의 객체를 추적 가능.
		- 80 inode / 56 data block 같은 작은 FS에는 과한 용량이지만 단순함을 위해 통째로 한 블록씩 씀.
	#### 그림에서의 위치 {toggle="true"}
		- block 1 = inode bitmap (`i`), block 2 = data bitmap (`d`).

### VSFS: Superblock {toggle="true"}
	#### Superblock이 담는 FS 전역 metadata {toggle="true"}
		- file system **type** (magic number 포함).
		- block size.
		- total number of blocks.
		- number of inodes.
		- number of data / inode bitmap blocks 등.
	#### 위치 {toggle="true"}
		- block 0 (`S`). mount 시 가장 먼저 읽혀 FS의 layout을 파악.

### Allocation Strategies {toggle="true"}
	#### 매핑 문제 {toggle="true"}
		- 파일을 디스크 블록들에 매핑하는 것은 가변 크기 address space를 물리 메모리에 매핑하는 것과 본질적으로 동일.
		- "논리 추상 → 물리 자원" 매핑이라는 공통 원리.
	#### 평가 기준 {toggle="true"}
		- **Fragmentation** (특히 *external*) 양.
		- 파일이 시간에 따라 자라날 수 있는가.
		- **Sequential** access 성능.
		- **Random** access에서 데이터 블록 찾는 속도.
		- 데이터 블록 추적용 metadata overhead.

### Contiguous Allocation {toggle="true"}
	#### 개요 {toggle="true"}
		- 파일을 **연속된 블록**에 통째로 할당.
		- Metadata = `<starting block#, length>` 한 쌍.
		- CD-ROM, IBM OS/360에서 사용.
	#### 평가 {toggle="true"}
		- ✓ Sequential access 매우 빠름, random access도 단순한 산술.
		- ✓ Metadata overhead 거의 없음.
		- ✗ **External fragmentation 극심** → 주기적 compaction 필요.
		- ✗ 파일을 키우려면 이동이 필요할 수도.

### Linked Allocation {toggle="true"}
	#### 개요 {toggle="true"}
		- 고정 크기 블록의 **linked list**.
		- Metadata = `<starting block#>` 만.
		- 각 데이터 블록 안에 다음 블록 포인터를 둠.
		- TOPS-10, Alto 등.
	#### 평가 {toggle="true"}
		- ✓ External fragmentation 없음, 파일 크기 키우기 쉬움.
		- ✗ Sequential 성능은 데이터 layout에 의존.
		- ✗ **Random access 매우 느림** (앞에서부터 따라가야 함).
		- ✗ 블록마다 포인터 공간 낭비 + 포인터가 손상되면 파일이 부서짐 (fragile).

### File Allocation Table (FAT) {toggle="true"}
	#### Linked allocation의 변형 {toggle="true"}
		- 모든 파일의 linked-list 정보를 **별도의 on-disk FAT 테이블** 에 모음.
		- FAT는 **main memory에 caching** → 디스크 seek 없이 next pointer를 따라감.
		- Metadata = `<starting block#>` + FAT 자체.
		- MS-DOS, Windows FAT12/16/32.
	#### 평가 {toggle="true"}
		- ✓ Random access 성능이 크게 개선 (메모리 안에서 chain 탐색).
		- ? 큰 FS로의 scalability (FAT 자체 크기가 비례해 커짐) — 추후 NTFS로 대체된 이유.

### Indexed Allocation {toggle="true"}
	#### 개요 {toggle="true"}
		- 각 파일에 **block pointer 배열** (index block) 을 둠.
		- 각 포인터가 대응 데이터 블록을 가리킴.
	#### 평가 {toggle="true"}
		- ✓ External fragmentation 없음, 파일 크기 키우기 쉬움 (max file size 한도 내).
		- ✓ Random access 직접 지원.
		- ? Sequential 성능은 layout에 의존.
		- ✗ **Metadata overhead 큼** — 대부분의 파일이 작은데도 큰 포인터 배열이 낭비됨.

### Multi-level Indexing {toggle="true"}
	#### 개요 {toggle="true"}
		- Indexed allocation의 변형 — **포인터 계층을 동적으로 할당**.
		- inode에는 **소수의 direct pointer** + 필요 시 **indirect pointer**들.
		- 예: Unix FFS, Linux Ext2/3 — direct / single / double / triple indirect.
	#### 평가 {toggle="true"}
		- ✓ 필요 없는 포인터 공간 낭비 X (작은 파일은 direct만).
		- ✗ 큰 파일은 주소 계산을 위해 **indirect block을 추가 read** 해야 함 → 메모리 캐싱으로 완화.

### Multi-level Indexing in VSFS {toggle="true"}
	#### 구성 (예제 계산) {toggle="true"}
		- inode 1개 = 256B; **12 direct pointer + 1 single indirect pointer**.
		- 4-byte disk address ⇒ 4KB block 안에 **1024개 포인터**.
		- **Max file size = (12 + 1024) × 4KB = 4144KB ≈ 4MB**.
	#### 시사점 {toggle="true"}
		- 작은 파일은 inode만 읽으면 끝 — 효율적.
		- 큰 파일이 되면 indirect block을 한 번 더 읽어야 함.

### Extent-based Allocation {toggle="true"}
	#### 개요 {toggle="true"}
		- 파일에 **여러 contiguous region (extent)** 를 할당.
		- Extent들을 **multi-level tree** (예: B+tree)로 조직.
		- 각 leaf = `<logical block#, physical block#, extent size>` 튜플.
		- 예: **Linux Ext4** (ext4_inode → header → index → leaf → extent → disk blocks).
	#### 평가 {toggle="true"}
		- ✓ Sequential 성능 좋고, metadata overhead 비교적 작음.
		- ✓ External fragmentation 합리적 수준.
		- ? Random access는 트리를 타고 내려가는 약간의 계산 필요.

### Directory Organization {toggle="true"}
	#### 공통 설계 {toggle="true"}
		- Directory도 **directory entry들을 담는 특별한 파일**.
		- 디렉터리가 커지면 여러 data block을 사용.
		- inode의 type bit로 file vs directory 구분.
	#### 표현 방식 비교 {toggle="true"}
		- **Table (fixed-length entries) / linear list**: 단순하나 entry 찾기에 **linear search**.
		- **Tree**: 정렬되어 평균 검색 시간 감소, 정렬된 listing 쉬움.
		- **Hash table**: 빠르나 파일 수 증가에 따른 **scalability** 확보가 관건.

### VSFS: Directory {toggle="true"}
	#### `<file name, inode number>` linear list {toggle="true"}
		- Linux Ext2 directory와 유사한 가변 길이 entry.
		- Entry 필드: `inode number | record length | name length | name`.
	#### 예제: `/dir` directory entries {toggle="true"}
		- ```
		  inum=5,  reclen=12, namelen=2, name="."
		  inum=2,  reclen=12, namelen=3, name=".."
		  inum=12, reclen=12, namelen=4, name="foo"
		  inum=0,  reclen=12, namelen=4, name="bar"        ← <deleted entry>
		  inum=24, reclen=16, namelen=7, name="foobar"
		  ```
		- `.` → 자기 (`/dir`의 inode 5), `..` → 부모 (root inode 2).
		- 삭제된 entry는 `inum=0` 같은 reserved 값으로 표시 — reclen 덕에 새 entry가 빈자리를 재사용 가능.
	#### 사고 거리 {toggle="true"}
		- "`/dir`의 inode 번호는?" → `.` entry의 inum (=5).
		- "root directory의 inode 번호는?" → `..` entry의 inum (=2) — UNIX 관례.

### Reading a File {toggle="true"}
	#### 시나리오: `open("/foo/bar")` 후 3 block read {toggle="true"}
		- 가정: superblock은 이미 메모리.
	#### `open(bar)` 단계 {toggle="true"}
		- root inode (inum=2, well-known) **read** → root inode block.
		- root data block **read** → entry `"foo"` 검색 → foo의 inum 획득.
		- foo inode **read** → foo data block **read** → entry `"bar"` 검색 → bar의 inum.
		- bar inode **read** → 권한 확인, 메모리의 per-process open file table에 fd 등록.
	#### 각 `read()` 단계 {toggle="true"}
		- bar inode **read** (block 위치 확인) → bar data[i] **read**.
		- inode에 **last-access time write** ("why?" — atime 갱신).
	#### 관찰 {toggle="true"}
		- **Allocation bitmap은 read 경로에서 건드리지 않음** — 이미 할당된 블록을 따라갈 뿐.
		- I/O 양은 **pathname 길이에 비례** — 디렉터리마다 inode + data read.

### Writing a File {toggle="true"}
	#### 시나리오: `create("/foo/bar")` 후 3 block write {toggle="true"}
	#### `create(/foo/bar)` 단계 {toggle="true"}
		- root inode **read** → root data **read** → foo inode **read** → foo data **read** ("why?" — bar entry 추가 위치 탐색).
		- inode bitmap **read/write** (bar용 free inode 할당).
		- 새 bar inode **write** (초기화).
		- foo data **write** (디렉터리에 `("bar", new_inum)` entry 추가).
		- foo inode **write** (mtime/size 등 갱신).
		- 새 bar inode **read** ("why?" — 같은 4KB block 안의 다른 inode를 보존하면서 **read-modify-write**).
	#### 각 `write()` 단계 (allocating write 한 번당 5 I/O) {toggle="true"}
		- data bitmap **read → write** (free block 찾고 사용 표시).
		- bar inode **read → write** (새 block 주소를 inode pointer에 기록).
		- bar data[i] **write** (실제 데이터).
	#### 총 비용 (예제) {toggle="true"}
		- 파일 생성 (open + create): 약 **10 I/O**.
		- 각 새 block write: **5 I/O**.
		- → "단순히 파일 하나 만들고 3블록 쓰기"인데도 디스크 트래픽이 상당함. (이게 caching/buffering이 절실한 이유 — OSTEP §40.7로 이어짐.)

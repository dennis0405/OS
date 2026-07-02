### File System Layers {toggle="true"}
	#### 계층 구조 (top → bottom) {toggle="true"}
		- **User-level software** → **Library** → 시스템 콜로 진입.
		- **POSIX API** (`open`, `read`, `write`, …) → **VFS** (Virtual File System): 다양한 FS를 공통 인터페이스로 추상화.
		- 실제 FS 구현: **Ext4 / XFS / BtrFS / ZFS / F2FS / …** 가 VFS 아래에 plug-in 되어 있음.
		- **Generic Block Interface** (`blk_read`, `blk_write`) → **Generic Block Layer**.
		- **Specific Block Interface** (protocol-specific) → **Device Driver** (SAS, SATA, NVMe) → **Disk interrupt handler**.
		- 최하단: **HDD** 또는 **SSD**.
	#### 핵심 아이디어 {toggle="true"}
		- VFS가 추상화 계층 역할 — 사용자/응용은 FS 종류를 몰라도 됨.
		- Block layer는 FS와 device driver 사이의 공용 큐/스케줄러.

### Storage: A Logical View {toggle="true"}
	#### Block interface abstraction {toggle="true"}
		- 디스크는 **고정 크기 (예: 512B) 블록의 1차원 배열** `0 … N-1` 로 추상화.
		- FS 입장에서 storage는 "addressable sector의 sequence"일 뿐.
	#### Operations {toggle="true"}
		- `Identify()` → 전체 sector 수 N 반환.
		- `Read(start sector#, # of sectors, buffer addresses)`.
		- `Write(start sector#, # of sectors, buffer addresses)`.

### Abstraction for Storage {toggle="true"}
	#### File {toggle="true"}
		- persistent storage에 기록된, 이름이 붙은 관련 정보 모음.
		- 각 파일에는 **inode number** (internal file ID)가 연결됨.
		- inode는 같은 file system 내에서 **unique**.
	#### Directory {toggle="true"}
		- 파일을 구조적으로 조직하는 수단.
		- 사용자 친화적 이름을 inode 번호로 매핑하는 **특수한 파일**: `<file name, inode number>` 리스트.
		- Directory 안에 directory를 둘 수 있어 **계층적 트리** 형성.

### File System Components {toggle="true"}
	#### File contents (data) {toggle="true"}
		- byte의 sequence — FS는 보통 내용이 뭔지 신경 쓰지 않음.
	#### File attributes (metadata / inode) {toggle="true"}
		- File size, block locations, owner & ACL, timestamps 등.
	#### File name {toggle="true"}
		- root부터의 full pathname으로 파일을 지정.
		- 예: `open("/etc/passwd", O_RDONLY);`
	#### Lookup 흐름 {toggle="true"}
		- `File name` → (directory) → `Inode number` → `File metadata (Inode)` → `File data`.

### File System: A Mapping Problem {toggle="true"}
	#### 본질 {toggle="true"}
		- FS의 일은 `<filename, data, metadata>` → `<a set of blocks>` 매핑.
		- 예: `"a.out"` 파일이 metadata 블록 1개 + data 블록 4개에 흩어져 있고, 디렉터리 entry가 `"a.out" → meta1`로 가리킴.
		- `"sky.jpg"`도 마찬가지로 `meta2` + data 블록들로 매핑.
	#### 시사점 {toggle="true"}
		- "어디에 inode를 두고, 어디에 데이터 블록을 두고, 자유 공간을 어떻게 관리할 것인가" 가 FS 설계의 핵심.

### File System Design Issues {toggle="true"}
	#### Goals {toggle="true"}
		- Performance, Reliability, Scalability.
	#### Design issues {toggle="true"}
		- metadata에 무엇을 담을지.
		- file name → metadata 위치를 어떻게 찾을지 (**pathname → metadata**).
		- data block을 어떻게 찾을지 (**<metadata, offset> → data block**).
		- metadata/data block의 할당·회수·free space 관리.
		- crash 후 어떻게 복구할지.

### File Attributes (POSIX Inode) {toggle="true"}
	#### Inode가 담는 정보 {toggle="true"}
		- **File type**: regular, directory, char/block dev, fifo, symbolic link, …
		- **Device ID** containing the file.
		- **Inode number**.
		- **Access permission**: `rwx` for owner(u) / group(g) / others(o).
		- **Number of hard links**.
		- **User ID & Group ID** of the owner.
		- **File size** in bytes.
		- **Number of 512B blocks** allocated.
		- **atime** (last access), **mtime** (last modification), **ctime** (last metadata change).
		- 기타 확장 속성.

### File Operations (POSIX) {toggle="true"}
	#### 기본 I/O {toggle="true"}
		- `int open(char *pathname, int flags, mode_t mode);`
		- `int creat(char *pathname, mode_t mode);`
		- `ssize_t read(int fd, void *buf, size_t count);`
		- `ssize_t write(int fd, void *buf, size_t count);`
		- `off_t lseek(int fd, off_t offset, int whence);`
		- `int close(int fd);`
		- `int fsync(int fd);`
	#### Name space 조작 {toggle="true"}
		- `int rename(char *oldpath, char *newpath);`
		- `int unlink(char *pathname);`
		- `int stat(char *path, struct stat *buf);`
		- `int link(char *oldpath, char *newpath);`
		- `int symlink(char *oldpath, char *newpath);`
	#### Mount {toggle="true"}
		- `int mount(char *source, char *target, char *fstype, unsigned long mountflags, void *data);`
		- `int umount(char *target);`

### Pathname Translation {toggle="true"}
	#### `open("/a/b/c", …)`의 단계 {toggle="true"}
		- `/` 디렉터리는 항상 알고 있으므로 먼저 연다.
		- `/`에서 entry `"a"` 검색 → `a`의 위치를 얻음.
		- `a`를 열어 `"b"` 검색 → `b`의 위치.
		- `b`를 열어 `"c"` 검색 → `c`의 위치.
		- 마지막으로 파일 `"c"`를 open.
		- **각 단계마다 permission check**.
	#### 성능 {toggle="true"}
		- FS는 directory path를 따라 내려가는 데 시간을 많이 씀.
		- OS는 **prefix lookup을 캐시** (dentry cache)해 성능을 끌어올림.

### Ensuring Persistence {toggle="true"}
	#### Write buffering (page cache) {toggle="true"}
		- FS는 write를 메모리(**page cache**)에 모아두었다가 나중에 디스크에 반영.
		- Linux는 보통 **최대 30초** 정도 지연 가능.
		- buffering은 성능에 좋지만, crash 시 손실 위험.
	#### `fsync()` / `fdatasync()` {toggle="true"}
		- `fsync(fd)`: 해당 파일의 dirty data를 모두 디스크에 내리고, disk write cache까지 flush.
		- 파일에 연관된 **metadata도 flush**.
		- `fdatasync(fd)`: data만 flush, metadata는 (필요한 경우 외에는) 안 함.
	#### 전형적 패턴 {toggle="true"}
		- ```
		  int fd = open("foo", O_CREAT | O_WRONLY | O_TRUNC);
		  int rc = write(fd, buffer, size);
		  rc = fsync(fd);
		  close(fd);
		  ```
		- DBMS 등 신뢰성이 중요한 응용에서 표준 패턴.

### Hard vs. Symbolic Links {toggle="true"}
	#### Hard link (`ln old.txt new.txt`) {toggle="true"}
		- 두 pathname이 **같은 inode 번호**를 공유.
		- 어느 쪽이 "원본"인지 구별할 수 없음.
		- inode가 **link count**를 보관 → `unlink`마다 감소.
		- count가 0이 되어야 inode와 데이터 블록이 해제됨.
		- **파일 시스템 경계를 넘을 수 없음** (inode 번호는 FS 안에서만 unique).
	#### Symbolic (soft) link (`ln -s old.txt new.txt`) {toggle="true"}
		- 새 파일이 다른 파일/디렉터리의 **pathname 문자열**을 데이터로 갖는 별도의 파일.
		- Windows의 "shortcut"에 해당.
		- 디렉터리도 가리킬 수 있고, FS 경계도 넘을 수 있음 (대신 dangling reference 위험).

### File System Mounting {toggle="true"}
	#### 왜 필요한가 {toggle="true"}
		- 파일 시스템은 **mount되어야** 비로소 process에서 접근 가능.
	#### Windows {toggle="true"}
		- **drive letter**에 mount: `C:\`, `D:\`, ….
	#### Unix {toggle="true"}
		- 기존의 **empty directory** (mount point)에 mount.
		- 서로 다른 FS를 같은 트리에 mount → **단일하고 큰 directory tree**를 형성.
		- 예: `/`, `/users`, `/users/sue`, `/users/jane`, `/users/prog`, `/users/doc` 등이 각기 다른 FS여도 사용자에게는 하나의 트리.

### Consistency Semantics {toggle="true"}
	#### Unix semantics {toggle="true"}
		- 파일을 process 간 공유 가능.
		- 열려 있는 파일에 대한 write는 같은 파일을 열고 있는 다른 사용자에게 **즉시** 보임.
	#### AFS (session) semantics {toggle="true"}
		- 열려 있는 파일에 대한 write가 **즉시 보이지 않음**.
		- 파일이 닫힌 뒤, **그 이후에 시작되는 session**에서만 변경 사항이 보임.
	#### Immutable-shared-files semantics {toggle="true"}
		- 생성자가 "shared"로 선언한 파일은 **수정 불가**.

### Summary {toggle="true"}
	#### Storage {toggle="true"}
		- 추상화: **고정 크기 블록의 sequence**.
		- `read(# start sector, # of sectors, buffer)` / `write(# start sector, # of sectors, buffer)`.
	#### File system {toggle="true"}
		- 추상화: **가변 크기의 파일과 디렉터리의 계층**.
		- `open(pathname, flags)` / `read(fd, size, buf)` / `write(fd, size, buf)` / `close(fd)`.
	#### Big picture {toggle="true"}
		- "block의 바다" 위에 "이름 붙은 파일과 디렉터리"의 환상을 입히는 것이 FS의 본질.

/* Validation runtime adapter for old libsolcompat ELF iterators.
 * libgcc expects a relocation bias, while old Solaris helpers report an
 * ET_EXEC mapping address. Keep this private until the runtime package is
 * independently qualified; no installed shared library is replaced here.
 */
#include <stddef.h>
#include <dlfcn.h>
struct info {unsigned long addr; const char *name; const void *phdr; unsigned short phnum;};
typedef int (*callback)(struct info*,size_t,void*);
typedef int (*iterator)(callback,void*);
struct adapter {callback cb;void *data;};
static int normalize(struct info *i,size_t size,void *data) {
 struct adapter *a=data;struct info copy=*i;
 if(i->addr) {
  const unsigned char *elf=(const unsigned char*)i->addr;
  if(elf[0]==0x7f&&elf[1]=='E'&&elf[2]=='L'&&elf[3]=='F'&&elf[4]==1&&elf[5]==2&&elf[16]==0&&elf[17]==2)copy.addr=0;
 }
 return a->cb(&copy,sizeof(copy),a->data);
}
int dl_iterate_phdr(callback cb,void *data) {
 iterator real=(iterator)dlsym(RTLD_NEXT,"dl_iterate_phdr");struct adapter a={cb,data};
 return real?real(normalize,&a):0;
}

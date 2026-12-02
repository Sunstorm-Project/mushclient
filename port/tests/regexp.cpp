#include "../solaris/startup.h"
#include "regexp_port.h"
#include <memory>
using namespace mushregexp;
static void require(bool ok,const char *why){if(!ok)throw std::runtime_error(why);}
int main(){
#if defined(__sun)
 sst_sol7_run_init_array();
#endif
 try{
  std::unique_ptr<t_regexp> empty(regcomp("^$"));
  require(regexec(empty.get(),""),"upstream empty-match preference default");
  std::unique_ptr<t_regexp> named(regcomp("^say (?<item>.*)$"));
  require(regexec(named.get(),"say torch"),"named match");
  require(named->GetWildcard(1)=="torch"&&named->GetWildcard(std::string("item"))=="torch","original captures");
  require(!regexec(named.get(),"look"),"no match");
  CString pattern=ConvertToRegularExpression("a.b*");
  require(pattern=="^a\\.b(.*?)$","upstream wildcard conversion");
  std::unique_ptr<t_regexp> wildcard(regcomp(pattern));
  require(regexec(wildcard.get(),"a.b tail")&&wildcard->GetWildcard(1)==" tail","wildcard match");
  std::unique_ptr<t_regexp> unicode(regcomp("^(.)$",PCRE_UTF8));
  require(regexec(unicode.get(),"\xc3\xa9")&&unicode->GetWildcard(1)=="\xc3\xa9","original UTF-8 regex");
  bool badUtf8=false;
  try{regexec(unicode.get(),"\xc3(");}catch(CException *e){badUtf8=true;e->Delete();}
  require(badUtf8,"original invalid UTF-8 error handling");
  bool rejected=false;try{std::unique_ptr<t_regexp> bad(regcomp("("));}catch(CException *e){rejected=true;e->Delete();}
  require(rejected,"invalid pattern rejected");
  puts("Original MUSHclient regexp/wildcard regression passed");return 0;
 }catch(CException *e){fprintf(stderr,"Regexp regression: %s\n",e->what());e->Delete();return 1;}
 catch(const std::exception &e){fprintf(stderr,"Regexp regression: %s\n",e.what());return 1;}
}

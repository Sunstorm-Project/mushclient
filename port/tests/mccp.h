// Compressed wire streams enter the original receive/decompression loop.
#pragma once
static std::string compressed(const std::string &text){
 uLongf size=compressBound(text.size());std::string result(size,'\0');
 if(compress2(reinterpret_cast<Bytef*>(&result[0]),&size,reinterpret_cast<const Bytef*>(text.data()),text.size(),9)!=Z_OK)
  throw std::runtime_error("fixture compression failed");
 result.resize(size);return result;
}
static void testMccp(){
 const std::string payload="red \x1b[31mRuby\x1b[0m\n";
 for(int version:{1,2}){
  unsigned char option=version==1?TELOPT_COMPRESS:TELOPT_COMPRESS2;
  std::string stream;stream+=char(IAC);stream+=char(WILL);stream+=char(option);
  stream+=char(IAC);stream+=char(SB);stream+=char(option);
  stream+=char(version==1?WILL:IAC);stream+=char(SE);
  stream+=compressed(payload);stream+="plain again\n";
  for(size_t split=0;split<=stream.size();++split){
   CMUSHclientDoc doc;doc.EnableDisplay();std::string output;
   doc.onDisplayLine=[&](std::unique_ptr<CLine> line){output.append(line->text,line->len);if(line->hard_return)output+='\n';};
   reply.clear();doc.Receive(stream.data(),split);doc.Receive(stream.data()+split,stream.size()-split);
   if(output!="red Ruby\nplain again\n"||doc.m_bReceiveFailed||doc.m_bCompress||doc.m_iMCCP_type!=version||reply!=std::string({char(IAC),char(DO),char(option)}))
    {fprintf(stderr,"MCCP version=%d split=%zu output=[%s] failed=%d compress=%d type=%d reply-size=%zu phase=%d\n",version,split,output.c_str(),doc.m_bReceiveFailed,doc.m_bCompress,doc.m_iMCCP_type,reply.size(),doc.m_phase);throw std::runtime_error("MCCP packet boundary/stream-end regression");}
  }
 }
 {CMUSHclientDoc doc;doc.EnableDisplay();std::string output;
  doc.onDisplayLine=[&](std::unique_ptr<CLine> line){output.append(line->text,line->len);if(line->hard_return)output+='\n';};
  std::string stream={char(IAC),char(WILL),char(TELOPT_COMPRESS2),char(IAC),char(SB),char(TELOPT_COMPRESS2),char(IAC),char(SE)};
  stream+=compressed(payload);stream+="tail\n";
  for(char c:stream)doc.Receive(&c,1);
  if(output!="red Ruby\ntail\n"||doc.m_bReceiveFailed)throw std::runtime_error("bytewise MCCP input");}
 {CMUSHclientDoc doc;int disconnected=0;doc.SetDisconnectCb([](void *p){++*static_cast<int*>(p);},&disconnected);
  std::string stream={char(IAC),char(WILL),char(TELOPT_COMPRESS2),char(IAC),char(SB),char(TELOPT_COMPRESS2),char(IAC),char(SE)};
  stream+="invalid zlib stream";doc.Receive(stream.data(),stream.size());
  if(!doc.m_bReceiveFailed||disconnected!=1)throw std::runtime_error("invalid MCCP stream disconnect");}
 {CMUSHclientDoc doc;doc.m_bDisableCompression=true;reply.clear();
  const char offer[]={char(IAC),char(WILL),char(TELOPT_COMPRESS2)};doc.Receive(offer,sizeof offer);
  if(reply!=std::string({char(IAC),char(DONT),char(TELOPT_COMPRESS2)}))throw std::runtime_error("disabled MCCP negotiation");}
 {CMUSHclientDoc doc;doc.EnableDisplay();std::string output;
  doc.onDisplayLine=[&](std::unique_ptr<CLine> line){output.append(line->text,line->len);if(line->hard_return)output+='\n';};
  std::string stream={char(IAC),char(WILL),char(TELOPT_COMPRESS2),char(IAC),char(SB),char(TELOPT_COMPRESS2),char(IAC),char(SE)};
  std::string large(45000,'x');large+='\n';stream+=compressed(large);
  doc.Receive(stream.data(),stream.size());
  if(output!=large||doc.m_bCompress||doc.m_bReceiveFailed)throw std::runtime_error("high-ratio MCCP output");}
}

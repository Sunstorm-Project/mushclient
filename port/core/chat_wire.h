// The original MudMaster and zChat frame encoders and decoders.
#pragma once
#include "../mfc_shim.h"
#include <cstdint>
#include <optional>
#include <stdexcept>

namespace mushchat {
#include "chat_constants.inc"

enum Protocol { eChatMudMaster, eChatZMud };

struct Frame {
    unsigned command;
    CString text;
};

class Wire {
public:
    explicit Wire(Protocol protocol,std::uint32_t stamp=0):
        m_iChatConnectionType(protocol),m_zChatStamp(stamp) {}

    void append(const char *bytes,int count){
        if(count<0 || count>maxBufferedBytes-m_outstanding_input.GetLength())
            throw std::length_error("Chat receive buffer exceeded");
        m_outstanding_input+=CString(bytes,count);
    }

    std::optional<Frame> next(){
        if(m_outstanding_input.IsEmpty())return {};
#include "chat_decode.inc"
        return {};
    }

    CString encode(int iMessage,const CString &strMessage,std::uint32_t iStamp=0){
        const bool stamped=iMessage==CHAT_TEXT_EVERYBODY || iMessage==CHAT_TEXT_PERSONAL ||
                           iMessage==CHAT_TEXT_GROUP;
        if(m_iChatConnectionType==eChatZMud){
            if(iMessage<0 || iMessage>65535 || strMessage.GetLength()>65535-(stamped?4:0))
                throw std::length_error("zChat frame exceeds wire limits");
        }else if(iMessage<0 || iMessage>=static_cast<unsigned char>(CHAT_END_OF_COMMAND) ||
                 (iMessage==CHAT_FILE_BLOCK && strMessage.GetLength()!=m_iFileBlockSize)){
            throw std::invalid_argument("Invalid MudMaster message type or file block");
        }
#include "chat_encode.inc"
        return strData;
    }

#include "chat_stamps.inc"

private:
    static constexpr int maxBufferedBytes=1024*1024;
    static constexpr int m_iFileBlockSize=500;
    Protocol m_iChatConnectionType;
    std::uint32_t m_zChatStamp;
    CString m_outstanding_input;
};
}

 static bool frame(dwgWriter15& w,std::uint32_t handle,std::vector<std::uint8_t>& body) {
  const auto it=std::find_if(w.m_objectMap.cbegin(),w.m_objectMap.cend(),[handle](const auto& p){return p.first==handle;});
  if(it==w.m_objectMap.cend())return false;
  const auto& bytes=w.m_buf.data();if(it->second>=bytes.size())return false;
  dwgBuffer f(const_cast<std::uint8_t*>(bytes.data()+it->second),bytes.size()-it->second);
  const auto length=f.getModularShort();const auto offset=f.getPosition();
  if(!f.isGood()||length<=0||offset+static_cast<std::size_t>(length)+2u>bytes.size()-it->second)return false;
  const auto crcOffset=offset+static_cast<std::size_t>(length);
  dwgBuffer payload(const_cast<std::uint8_t*>(bytes.data()+it->second),crcOffset);
  dwgBuffer crc(const_cast<std::uint8_t*>(bytes.data()+it->second+crcOffset),2u);
  if(payload.crc8(0xC0C1u,0,static_cast<std::int32_t>(crcOffset))!=crc.getRawShort16()||!crc.isGood())return false;
  body.assign(bytes.begin()+it->second+offset,bytes.begin()+it->second+crcOffset);return true;
 }

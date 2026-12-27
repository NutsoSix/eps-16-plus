// The built-in sound bank. Every sound is synthesised here from scratch when it is loaded:
// no recordings, nothing copied from anyone's disks.
#pragma once
#include "Model.h"
namespace eps
{
const std::vector<std::string>& factoryNames();
std::shared_ptr<const Instrument> makeFactory (const std::string& name);
std::shared_ptr<Instrument> instrumentFromWave (const std::string& name, std::shared_ptr<const Wave>, int root = 60);
uint32_t nextUid();
SeqBank factorySequences();
}

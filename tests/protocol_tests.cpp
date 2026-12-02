#include "packetinfo.h"
#include "everquest.h"
#include <QCoreApplication>
#include <QTemporaryFile>
#include <cstring>
#include <iostream>

static_assert(sizeof(playerSpawnPosStruct) == 28);
static_assert(sizeof(playerSelfPosStruct) == 42);
int main(int argc, char** argv)
{
  QCoreApplication app(argc, argv);
  EQPacketTypeDB types;
  EQPacketOPCodeDB zone, world;
  if (!zone.load(types, QString(argv[1]) + "/zoneopcodes.xml") ||
      !world.load(types, QString(argv[1]) + "/worldopcodes.xml")) return 1;
  if (zone.find(QString("OP_ClientUpdate")) != zone.find(uint16_t(0x2c7e)) ||
      !zone.find(uint16_t(0x2c7e)) || !zone.find(uint16_t(0x111c))) return 2;
  // Wire words encode independent signed coordinates, velocity, and heading.
  const uint32_t wire[] = { 0x00020001, 7u | (123u << 13),
      (1u << 19) - 9u, 456u | (17u << 19),
      789u | (((1u << 13) - 3u) << 19), 2048u | (5u << 12), 6u };
  playerSpawnPosStruct pos{};
  std::memcpy(&pos, wire, sizeof(pos));
  if (pos.spawnId != 1 || pos.deltaX != 7 || pos.pitch != 123 ||
      pos.z != -9 || pos.x != 456 || pos.animation != 17 || pos.y != 789 ||
      pos.deltaZ != -3 || pos.heading != 2048 || pos.deltaY != 5 || pos.deltaHeading != 6) return 3;
  QTemporaryFile invalid;
  if (!invalid.open()) return 5;
  invalid.write("<seqopcodes><opcode name='missing-id'/></seqopcodes>"); invalid.flush();
  EQPacketOPCodeDB bad;
  if (bad.load(types, invalid.fileName())) return 4;
  std::cout << "Opcode tables, malformed XML rejection and position wire layout passed\n";
}

// The opcodes of system 10 end to end with a FakeClient: accepted, rejected,
// malformed, repeated request_id and the flood limit (S7, S8).
#include "game/core/game_events.hpp"
#include "game/systems/s10_inventory/tests/fakes.hpp"
#include "tests/tf_test.hpp"

using namespace tf;
using namespace tf::s10;
using namespace tf::s10::test;

namespace {

void write_swap(ByteBuffer& b, std::uint32_t request_id, SlotKey src, std::uint64_t src_guid, SlotKey dst, std::uint64_t dst_guid) {
    b.write_u32(request_id);
    b.write_u8(src.container);
    b.write_u8(src.slot);
    b.write_u64(src_guid);
    b.write_u8(dst.container);
    b.write_u8(dst.slot);
    b.write_u64(dst_guid);
}

std::uint32_t request_of(const Packet& packet) {
    ByteBuffer copy(std::span(packet.payload.data()));
    return copy.read_u32().value_or(0);
}

}  // namespace

TF_TEST(inventory_opcode_swap_replies_with_update) {
    Fixture f;
    const auto a = f.put(0, 21, kSword);
    f.client.send(Opcode::CMSG_SWAP_ITEM, [&](ByteBuffer& b) { write_swap(b, 7, {0, 21}, a, {0, 25}, 0); });
    f.tw.tick();
    auto update = f.client.expect(Opcode::SMSG_INVENTORY_UPDATE);
    TF_CHECK(update.has_value());
    if (!update) return;
    ByteBuffer b(std::span(update->payload.data()));
    TF_CHECK_EQ(b.read_u32().value_or(0), 7u);
    const auto containers = b.read_u8().value_or(0);
    for (int i = 0; i < containers; ++i) {
        b.read_u8();
        b.read_u8();
    }
    TF_CHECK_EQ(b.read_u8().value_or(0), 2u);  // source emptied, destination filled
    TF_CHECK_EQ(f.at(0, 25)->guid, a);
}

TF_TEST(inventory_opcode_rejection_sends_error_and_changes_nothing) {
    Fixture f;
    const auto a = f.put(0, 21, kSword);
    f.client.send(Opcode::CMSG_SWAP_ITEM, [&](ByteBuffer& b) { write_swap(b, 3, {0, 21}, a + 99, {0, 25}, 0); });
    f.client.send(Opcode::CMSG_DESTROY_ITEM, [&](ByteBuffer& b) {
        b.write_u32(4);
        b.write_u8(0);
        b.write_u8(21);
        b.write_u64(a);
        b.write_u32(0);  // invalid count
        b.write_u8(1);
    });
    f.tw.tick();
    auto packets = f.client.take_received();
    TF_CHECK_EQ(packets.size(), 2u);
    if (packets.size() == 2) {
        TF_CHECK(packets[0].opcode == Opcode::SMSG_INVENTORY_ERROR);
        TF_CHECK_EQ(request_of(packets[0]), 3u);
        TF_CHECK_EQ(error_of(packets[0]), code(InventoryError::INV_ITEM_NOT_FOUND));
        TF_CHECK_EQ(error_of(packets[1]), code(InventoryError::INV_INVALID_COUNT));
    }
    TF_CHECK_EQ(f.at(0, 21)->guid, a);
}

TF_TEST(inventory_opcode_split_equip_autostore_destroy) {
    Fixture f;
    const auto ore = f.put(0, 21, kOre, 10);
    const auto chest = f.put(0, 22, kChest);
    f.client.send(Opcode::CMSG_SPLIT_ITEM, [&](ByteBuffer& b) {
        b.write_u32(1);
        b.write_u8(0);
        b.write_u8(21);
        b.write_u64(ore);
        b.write_u8(0);
        b.write_u8(30);
        b.write_u32(4);
    });
    f.client.send(Opcode::CMSG_EQUIP_ITEM, [&](ByteBuffer& b) {
        b.write_u32(2);
        b.write_u8(0);
        b.write_u8(22);
        b.write_u64(chest);
    });
    f.client.send(Opcode::CMSG_AUTOSTORE_ITEM, [&](ByteBuffer& b) {
        b.write_u32(3);
        b.write_u8(0);
        b.write_u8(4);
        b.write_u64(chest);
    });
    f.client.send(Opcode::CMSG_DESTROY_ITEM, [&](ByteBuffer& b) {
        b.write_u32(4);
        b.write_u8(0);
        b.write_u8(21);
        b.write_u64(ore);
        b.write_u32(6);
        b.write_u8(0);
    });
    f.tw.tick();
    TF_CHECK_EQ(f.client.count(Opcode::SMSG_INVENTORY_UPDATE), 4u);
    TF_CHECK_EQ(f.client.count(Opcode::SMSG_INVENTORY_ERROR), 0u);
    TF_CHECK(f.at(0, 21) == nullptr);       // destroyed 6 of the remaining 6
    TF_CHECK_EQ(f.at(0, 30)->count, 4u);    // the split part
    TF_CHECK_EQ(f.at(0, 22)->guid, chest);  // equipped and stored back in the free slot
}

TF_TEST(inventory_opcode_repeated_request_is_applied_once) {
    Fixture f;
    const auto ore = f.put(0, 21, kOre, 10);
    auto split = [&](ByteBuffer& b) {
        b.write_u32(42);
        b.write_u8(0);
        b.write_u8(21);
        b.write_u64(ore);
        b.write_u8(0);
        b.write_u8(30);
        b.write_u32(3);
    };
    f.client.send(Opcode::CMSG_SPLIT_ITEM, split);
    f.client.send(Opcode::CMSG_SPLIT_ITEM, split);
    f.tw.tick();
    auto packets = f.client.take_received();
    TF_CHECK_EQ(packets.size(), 2u);
    if (packets.size() == 2) TF_CHECK(packets[0].payload.data() == packets[1].payload.data());  // same answer
    TF_CHECK_EQ(f.at(0, 21)->count, 7u);
    TF_CHECK_EQ(f.at(0, 30)->count, 3u);
}

// Cut in combat and back in the same body (02, R43): the new client numbers its
// requests from 1 again, and they are not the old ones.
TF_TEST(inventory_opcode_same_number_after_coming_back_is_a_new_request) {
    Fixture f;
    const auto ore = f.put(0, 21, kOre, 10);
    auto split_to = [&](std::uint8_t slot) {
        f.client.send(Opcode::CMSG_SPLIT_ITEM, [&](ByteBuffer& b) {
            b.write_u32(1);
            b.write_u8(0);
            b.write_u8(21);
            b.write_u64(ore);
            b.write_u8(0);
            b.write_u8(slot);
            b.write_u32(3);
        });
        f.tw.tick();
    };
    split_to(30);
    f.tw.world().events().publish(PlayerEnteredWorld{f.player->guid(), false, true});
    split_to(31);
    TF_CHECK_EQ(f.at(0, 21)->count, 4u);
    TF_CHECK(f.at(0, 31) != nullptr);
}

TF_TEST(inventory_opcode_malformed_is_dropped) {
    Fixture f;
    f.client.send(Opcode::CMSG_SWAP_ITEM, [](ByteBuffer& b) { b.write_u32(1); });
    f.tw.tick();
    TF_CHECK(f.client.take_received().empty());
}

TF_TEST(inventory_opcode_flood_limit_drops_extra_requests) {
    Fixture f;
    const auto a = f.put(0, 21, kSword);
    for (std::uint32_t i = 1; i <= 50; ++i) {
        f.client.send(Opcode::CMSG_SWAP_ITEM, [&](ByteBuffer& b) { write_swap(b, i, {0, 21}, a + 99, {0, 25}, 0); });
    }
    f.tw.tick();
    TF_CHECK_EQ(f.client.count(Opcode::SMSG_INVENTORY_ERROR), 20u);
    f.tw.advance(std::chrono::milliseconds(1100));
    f.client.send(Opcode::CMSG_SWAP_ITEM, [&](ByteBuffer& b) { write_swap(b, 99, {0, 21}, a, {0, 25}, 0); });
    f.tw.tick();
    TF_CHECK_EQ(f.client.count(Opcode::SMSG_INVENTORY_UPDATE), 1u);
}

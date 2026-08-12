#include <gtest/gtest.h>
#include <stdexcept>
#include <string>
#include "key_value_store.hpp"

namespace
{
    class KeyValueStoreTest : public ::testing::Test
    {
    protected:
        void SetUp() override
        {
            store = std::make_unique<kvdb::KeyValueStore>();
        }

        std::unique_ptr<kvdb::KeyValueStore> store;
    };

    TEST_F(KeyValueStoreTest, CreateInsertsRetrievableRecord)
    {
        store->create("username", "fiza_ahmed");
        EXPECT_EQ(store->read("username"), "fiza_ahmed");
    }

    TEST_F(KeyValueStoreTest, CreateIncreasesCount)
    {
        ASSERT_EQ(store->count(), 0u);
        store->create("a", "1");
        EXPECT_EQ(store->count(), 1u);
        store->create("b", "2");
        EXPECT_EQ(store->count(), 2u);
    }

    TEST_F(KeyValueStoreTest, CreateWithEmptyKeyThrowsInvalidArgument)
    {
        EXPECT_THROW(store->create("", "some value"), std::invalid_argument);
    }

    TEST_F(KeyValueStoreTest, CreateWithEmptyKeyDoesNotInsertRecord)
    {
        EXPECT_THROW(store->create("", "some value"), std::invalid_argument);
        EXPECT_EQ(store->count(), 0u);
    }

    TEST_F(KeyValueStoreTest, CreateDuplicateKeyThrowsInvalidArgument)
    {
        store->create("role", "admin");
        EXPECT_THROW(store->create("role", "moderator"), std::invalid_argument);
    }

    TEST_F(KeyValueStoreTest, CreateDuplicateKeyDoesNotOverwriteOriginalValue)
    {
        store->create("role", "admin");
        EXPECT_THROW(store->create("role", "moderator"), std::invalid_argument);
        EXPECT_EQ(store->read("role"), "admin");
    }

    TEST_F(KeyValueStoreTest, CreateDuplicateKeyDoesNotIncreaseCount)
    {
        store->create("role", "admin");
        ASSERT_EQ(store->count(), 1u);
        EXPECT_THROW(store->create("role", "moderator"), std::invalid_argument);
        EXPECT_EQ(store->count(), 1u);
    }

    TEST_F(KeyValueStoreTest, KeysAreCaseSensitive)
    {
        store->create("role", "admin");
        EXPECT_NO_THROW(store->create("Role", "moderator"));
        EXPECT_EQ(store->count(), 2u);
        EXPECT_EQ(store->read("role"), "admin");
        EXPECT_EQ(store->read("Role"), "moderator");
    }

    TEST_F(KeyValueStoreTest, ReadReturnsCorrectValueForExistingKey)
    {
        store->create("bio", "C++ systems engineering student");
        EXPECT_EQ(store->read("bio"), "C++ systems engineering student");
    }

    TEST_F(KeyValueStoreTest, ReadOnMissingKeyThrowsOutOfRange)
    {
        EXPECT_THROW(store->read("does_not_exist"), std::out_of_range);
    }

    TEST_F(KeyValueStoreTest, ReadOnEmptyStoreThrowsOutOfRange)
    {
        ASSERT_EQ(store->count(), 0u);
        EXPECT_THROW(store->read("anything"), std::out_of_range);
    }

    TEST_F(KeyValueStoreTest, UpdateChangesExistingValue)
    {
        store->create("status", "pending");
        store->update("status", "approved");
        EXPECT_EQ(store->read("status"), "approved");
    }

    TEST_F(KeyValueStoreTest, UpdateDoesNotChangeCount)
    {
        store->create("status", "pending");
        ASSERT_EQ(store->count(), 1u);
        store->update("status", "approved");
        EXPECT_EQ(store->count(), 1u);
    }

    TEST_F(KeyValueStoreTest, UpdateOnMissingKeyThrowsOutOfRange)
    {
        EXPECT_THROW(store->update("ghost", "value"), std::out_of_range);
    }

    TEST_F(KeyValueStoreTest, UpdateOnMissingKeyDoesNotInsertRecord)
    {
        EXPECT_THROW(store->update("ghost", "value"), std::out_of_range);
        EXPECT_EQ(store->count(), 0u);
    }

    TEST_F(KeyValueStoreTest, RemoveDeletesExistingRecord)
    {
        store->create("temp", "value");
        ASSERT_EQ(store->count(), 1u);
        store->remove("temp");
        EXPECT_EQ(store->count(), 0u);
        EXPECT_THROW(store->read("temp"), std::out_of_range);
    }

    TEST_F(KeyValueStoreTest, RemoveOnMissingKeyThrowsOutOfRange)
    {
        EXPECT_THROW(store->remove("ghost"), std::out_of_range);
    }

    TEST_F(KeyValueStoreTest, RemoveOnlyAffectsTargetedKey)
    {
        store->create("keep_a", "1");
        store->create("delete_me", "2");
        store->create("keep_b", "3");
        store->remove("delete_me");
        EXPECT_EQ(store->count(), 2u);
        EXPECT_EQ(store->read("keep_a"), "1");
        EXPECT_EQ(store->read("keep_b"), "3");
        EXPECT_THROW(store->read("delete_me"), std::out_of_range);
    }

    TEST_F(KeyValueStoreTest, RemoveThenRecreateSameKeySucceeds)
    {
        store->create("recyclable", "first");
        store->remove("recyclable");
        EXPECT_NO_THROW(store->create("recyclable", "second"));
        EXPECT_EQ(store->read("recyclable"), "second");
    }

    TEST_F(KeyValueStoreTest, CountIsZeroForNewStore)
    {
        EXPECT_EQ(store->count(), 0u);
    }

    TEST_F(KeyValueStoreTest, ListAllOnEmptyStoreReturnsEmptyVector)
    {
        auto records = store->listAll();
        EXPECT_TRUE(records.empty());
    }

    TEST_F(KeyValueStoreTest, ListAllReturnsAllRecordsSortedByKey)
    {
        store->create("zebra", "z");
        store->create("apple", "a");
        store->create("mango", "m");
        auto records = store->listAll();
        ASSERT_EQ(records.size(), 3u);
        EXPECT_EQ(records[0].first, "apple");
        EXPECT_EQ(records[1].first, "mango");
        EXPECT_EQ(records[2].first, "zebra");
    }

    TEST_F(KeyValueStoreTest, HandlesVeryLongValuePayload)
    {
        const std::string massivePayload(100000, 'x');
        store->create("big_blob", massivePayload);
        EXPECT_EQ(store->read("big_blob").size(), 100000u);
        EXPECT_EQ(store->read("big_blob"), massivePayload);
    }

    TEST_F(KeyValueStoreTest, HandlesManyKeysWithoutCollisionOrDataLoss)
    {
        constexpr int numKeys = 5000;
        for (int i = 0; i < numKeys; ++i)
        {
            store->create("key_" + std::to_string(i), "value_" + std::to_string(i));
        }
        ASSERT_EQ(store->count(), static_cast<size_t>(numKeys));
        EXPECT_EQ(store->read("key_0"), "value_0");
        EXPECT_EQ(store->read("key_2500"), "value_2500");
        EXPECT_EQ(store->read("key_4999"), "value_4999");
    }

    TEST_F(KeyValueStoreTest, HandlesValueContainingSpacesAndPunctuation)
    {
        const std::string value = "This is a sentence! Does it survive intact? Yes, it should.";
        store->create("note", value);
        EXPECT_EQ(store->read("note"), value);
    }

    TEST_F(KeyValueStoreTest, HandlesValueThatLooksLikeAnotherCommand)
    {
        store->create("payload", "DELETE everything FROM users");
        EXPECT_EQ(store->read("payload"), "DELETE everything FROM users");
    }
}

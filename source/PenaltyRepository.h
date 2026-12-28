#ifndef PENALTYREPOSITORY_H
#define PENALTYREPOSITORY_H

#include "Database.h"
#include "PenaltyRecord.h"
#include "TimeUtils.h"
#include <optional>
#include <vector>
#include <string>

class PenaltyRepository {
private:
    Database& db;

public:
    explicit PenaltyRepository(Database& database) : db(database) {}

    void startPenaltyRecord(const PenaltyRecord& pr);
    [[nodiscard]]bool markAsPaid(int recordID, const SysClock::time_point& paidAt);

    [[nodiscard]]bool removePenaltiesByISBN(const std::string& isbn);
    [[nodiscard]]bool removePenaltiesByMemberID(const std::string& memberID);

    std::optional<PenaltyRecord> findPenaltyByRecordID(int recordID) const;

    [[nodiscard]]bool memberHasUnpaidPenalty(const std::string& memberID) const;
    [[nodiscard]]bool bookHasUnpaidPenalty(const std::string& isbn) const;

    void fetchPenaltyRecords(std::vector<PenaltyRecord>& penaltyRecords, int limit, int offset) const;

};

#endif
#include "PenaltyRepository.h"
#include <stdexcept>

void PenaltyRepository::startPenaltyRecord(const PenaltyRecord& pr) {
    const char* insertPenaltyRecord = "INSERT INTO Fines (recordID, penaltyAmount, createdAt, paidAt) "
                                      "VALUES (?, ?, ?, ?);";

    sqlite3_stmt* stmt = nullptr;

    int result = sqlite3_prepare_v2(db.handle(), insertPenaltyRecord, -1, &stmt, nullptr);
    if(result != SQLITE_OK) {
        std::string errorMsg = sqlite3_errmsg(db.handle());
        throw std::runtime_error("Failed to prepare the statement: " + errorMsg);
    }

    sqlite3_bind_int(stmt, 1, pr.getRecordID());
    sqlite3_bind_int(stmt, 2, pr.getPenaltyAmount());
    sqlite3_bind_text(stmt, 3, timeToString(pr.getCreatedAt()).c_str(), -1, SQLITE_TRANSIENT);
    if(pr.getPaidAt().has_value()) {
        std::string paidAt = timeToString(pr.getPaidAt().value());
        sqlite3_bind_text(stmt, 4, paidAt.c_str(), -1, SQLITE_TRANSIENT);
    }else
        sqlite3_bind_null(stmt, 4);

    result = sqlite3_step(stmt);
    if(result != SQLITE_DONE) {
        std::string errorMsg = sqlite3_errmsg(db.handle());
        sqlite3_finalize(stmt);
        throw std::runtime_error("Failed to execute the prepared statement: " + errorMsg);
    }

    sqlite3_finalize(stmt);
}

bool PenaltyRepository::markAsPaid(int recordID, const SysClock::time_point& paidAt) {
    const char* markPaid = "UPDATE Fines SET paidAt = ? WHERE recordID = ? AND paidAt IS NULL;";

    sqlite3_stmt* stmt = nullptr;

    int result = sqlite3_prepare_v2(db.handle(), markPaid, -1, &stmt, nullptr);
    if(result != SQLITE_OK) {
        std::string errorMsg = sqlite3_errmsg(db.handle());
        throw std::runtime_error("Failed to prepare the statement: " + errorMsg);
    }

    sqlite3_bind_text(stmt, 1, timeToString(paidAt).c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 2, recordID);

    result = sqlite3_step(stmt);
    if(result != SQLITE_DONE) {
        std::string errorMsg = sqlite3_errmsg(db.handle());
        sqlite3_finalize(stmt);
        throw std::runtime_error("Failed to execute the prepared statement: " + errorMsg);
    }
    int affect = sqlite3_changes(db.handle());
    sqlite3_finalize(stmt);

    if(!affect)//ceza bulunmuyor yada zaten ödenmiş
        return false;

    return true;
}


bool PenaltyRepository::removePenaltiesByISBN(const std::string& isbn) {//Fines tablosunda isbn yok, BorrowRecords üzerinden bulunuyor.
    const char* removePenalty = "DELETE FROM Fines WHERE recordID IN (SELECT recordID FROM BorrowRecords WHERE isbn = ?);";

    sqlite3_stmt* stmt = nullptr;

    int result = sqlite3_prepare_v2(db.handle(), removePenalty, -1, &stmt, nullptr);
    if(result != SQLITE_OK) {
        std::string errorMsg = sqlite3_errmsg(db.handle());
        throw std::runtime_error("Failed to prepare the statement: " + errorMsg);
    }

    sqlite3_bind_text(stmt, 1, isbn.c_str(), -1, SQLITE_TRANSIENT);

    result = sqlite3_step(stmt);
    if(result != SQLITE_DONE) {
        std::string errorMsg = sqlite3_errmsg(db.handle());
        sqlite3_finalize(stmt);
        throw std::runtime_error("Failed to execute the prepared statement: " + errorMsg);
    }
    int affect = sqlite3_changes(db.handle());
    sqlite3_finalize(stmt);

    if(!affect)//bu isbn ile ceza bulunmuyor
        return false;

    return true;
}

bool PenaltyRepository::removePenaltiesByMemberID(const std::string& memberID) {//Fines tablosunda memberID yok, BorrowRecords üzerinden bulunuyor.
    const char* removePenalty = "DELETE FROM Fines WHERE recordID IN (SELECT recordID FROM BorrowRecords WHERE memberID = ?);";

    sqlite3_stmt* stmt = nullptr;

    int result = sqlite3_prepare_v2(db.handle(), removePenalty, -1, &stmt, nullptr);
    if(result != SQLITE_OK) {
        std::string errorMsg = sqlite3_errmsg(db.handle());
        throw std::runtime_error("Failed to prepare the statement: " + errorMsg);
    }

    sqlite3_bind_text(stmt, 1, memberID.c_str(), -1, SQLITE_TRANSIENT);

    result = sqlite3_step(stmt);
    if(result != SQLITE_DONE) {
        std::string errorMsg = sqlite3_errmsg(db.handle());
        sqlite3_finalize(stmt);
        throw std::runtime_error("Failed to execute the prepared statement: " + errorMsg);
    }
    int affect = sqlite3_changes(db.handle());
    sqlite3_finalize(stmt);

    if(!affect)//bu üyeye ait ceza bulunmuyor
        return false;

    return true;
}


std::optional<PenaltyRecord> PenaltyRepository::findPenaltyByRecordID(int recordID) const {
    const char* findPenalty = "SELECT penaltyAmount, createdAt, paidAt FROM Fines WHERE recordID = ?;";

    sqlite3_stmt* stmt = nullptr;

    int result = sqlite3_prepare_v2(db.handle(), findPenalty, -1, &stmt, nullptr);
    if(result != SQLITE_OK) {
        std::string errorMsg = sqlite3_errmsg(db.handle());
        throw std::runtime_error("Failed to prepare the statement: " + errorMsg);
    }

    sqlite3_bind_int(stmt, 1, recordID);

    result = sqlite3_step(stmt);
    if(result == SQLITE_ROW) {
        int amount = sqlite3_column_int(stmt, 0);
        std::string createdAt = reinterpret_cast<const char*> (sqlite3_column_text(stmt, 1));
        std::optional<SysClock::time_point> paidAt = std::nullopt;
        int res = sqlite3_column_type(stmt, 2);
        if(res != SQLITE_NULL) {
            std::string paidAtStr = reinterpret_cast<const char*> (sqlite3_column_text(stmt, 2));
            paidAt = stringToTime(paidAtStr);
        }
        sqlite3_finalize(stmt);
        PenaltyRecord penaltyRecord(recordID, amount, stringToTime(createdAt), paidAt);
        return penaltyRecord;
    }

    if(result == SQLITE_DONE) {
        sqlite3_finalize(stmt);
        return std::nullopt;
    }

    std::string errorMsg = sqlite3_errmsg(db.handle());
    sqlite3_finalize(stmt);
    throw std::runtime_error("Failed to execute the prepared statement: " + errorMsg);
}


bool PenaltyRepository::memberHasUnpaidPenalty(const std::string& memberID) const {
    const char* penaltyCount = "SELECT EXISTS(SELECT 1 FROM Fines WHERE paidAt IS NULL AND recordID IN (SELECT recordID FROM BorrowRecords WHERE memberID = ?));";

    sqlite3_stmt* stmt = nullptr;

    int result = sqlite3_prepare_v2(db.handle(), penaltyCount, -1, &stmt, nullptr);
    if(result != SQLITE_OK) {
        std::string errorMsg = sqlite3_errmsg(db.handle());
        throw std::runtime_error("Failed to prepare the statement: " + errorMsg);
    }
    sqlite3_bind_text(stmt, 1, memberID.c_str(), -1, SQLITE_TRANSIENT);

    result = sqlite3_step(stmt);
    if(result == SQLITE_ROW) {
        int nmbr = sqlite3_column_int(stmt, 0);
        sqlite3_finalize(stmt);
        return nmbr != 0;
    } else {
        std::string errorMsg = sqlite3_errmsg(db.handle());
        sqlite3_finalize(stmt);
        throw std::runtime_error("Failed to execute the prepared statement: " + errorMsg);
    }
}

bool PenaltyRepository::bookHasUnpaidPenalty(const std::string& isbn) const {
    const char* penaltyCount = "SELECT EXISTS(SELECT 1 FROM Fines WHERE paidAt IS NULL AND recordID IN (SELECT recordID FROM BorrowRecords WHERE isbn = ?));";

    sqlite3_stmt* stmt = nullptr;

    int result = sqlite3_prepare_v2(db.handle(), penaltyCount, -1, &stmt, nullptr);
    if(result != SQLITE_OK) {
        std::string errorMsg = sqlite3_errmsg(db.handle());
        throw std::runtime_error("Failed to prepare the statement: " + errorMsg);
    }
    sqlite3_bind_text(stmt, 1, isbn.c_str(), -1, SQLITE_TRANSIENT);

    result = sqlite3_step(stmt);
    if(result == SQLITE_ROW) {
        int nmbr = sqlite3_column_int(stmt, 0);
        sqlite3_finalize(stmt);
        return nmbr != 0;
    } else {
        std::string errorMsg = sqlite3_errmsg(db.handle());
        sqlite3_finalize(stmt);
        throw std::runtime_error("Failed to execute the prepared statement: " + errorMsg);
    }
}


void PenaltyRepository::fetchPenaltyRecords(std::vector<PenaltyRecord>& penaltyRecords, int limit, int offset) const {
    penaltyRecords.clear();

    const char* showPenaltyRecord =
    "SELECT recordID, penaltyAmount, createdAt, paidAt "
    "FROM Fines "
    "ORDER BY createdAt, recordID "
    "LIMIT ? OFFSET ?;";

    sqlite3_stmt* stmt = nullptr;

    int result = sqlite3_prepare_v2(db.handle(), showPenaltyRecord, -1, &stmt, nullptr);
    if(result != SQLITE_OK) {
        std::string errorMsg = sqlite3_errmsg(db.handle());
        throw std::runtime_error("Failed to prepare the statement: " + errorMsg);
    }

    sqlite3_bind_int(stmt, 1, limit);
    sqlite3_bind_int(stmt, 2, offset);

    while((result = sqlite3_step(stmt)) == SQLITE_ROW) {
        int recordID = sqlite3_column_int(stmt, 0);
        int amount = sqlite3_column_int(stmt, 1);
        std::string createdAt = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
        std::optional<SysClock::time_point> paidAt = std::nullopt;
        int res = sqlite3_column_type(stmt, 3);
        if(res != SQLITE_NULL) {
            std::string paidAtStr = reinterpret_cast<const char*> (sqlite3_column_text(stmt, 3));
            paidAt = stringToTime(paidAtStr);
        }

        PenaltyRecord penaltyRecord(recordID, amount, stringToTime(createdAt), paidAt);
        penaltyRecords.push_back(penaltyRecord);
    }

    if(result != SQLITE_DONE) {
        penaltyRecords.clear();
        std::string errorMsg = sqlite3_errmsg(db.handle());
        sqlite3_finalize(stmt);
        throw std::runtime_error("Failed to read penalty record: " + errorMsg);
    }
    sqlite3_finalize(stmt);
}

#ifndef LIBRARY_H
#define LIBRARY_H

#include "Database.h"
#include "BookRepository.h"
#include "MemberRepository.h"
#include "BorrowRepository.h"
#include "PenaltyRepository.h"
#include "BookApiClient.h"
#include "Member.h"
#include "TimeUtils.h"
#include <string>

class Library{
private:
   Database db;
   BookRepository bookRepo{db};
   MemberRepository memberRepo{db};
   BorrowRepository borrowRepo{db};
   PenaltyRepository penaltyRepo{db};

   BookApiClient bookApiClient;

   static constexpr int dailyPenalty = 500;
   void createPenaltyIfLate(const BorrowRecord& br, const SysClock::time_point& returnDate);

public:
   bool addBookByISBN(const std::string& isbn, int stock);
   bool removeBook(const std::string& isbn);

   bool addMember(const Member& m);
   bool removeMember(const std::string& id);

   bool borrowBook(const std::string& memberID, const std::string& isbn);
   bool returnBook(const std::string& memberID, const std::string& isbn);
   bool payPenalty(int recordID);

   void displayBooks(int limit, int offset) const;
   void displayMembers(int limit, int offset) const;
   void displayBorrowRecords(int limit, int offset) const;
   void displayPenalties(int limit, int offset) const;

};

#endif

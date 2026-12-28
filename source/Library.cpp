#include "Library.h"
#include <vector>
#include <iostream>
#include <optional>
#include <chrono>


bool Library::addBookByISBN(const std::string& isbn, int stock) {
    if(stock <= 0) {
        std::cerr << "Stock must be positive" << std::endl;
        return false;
    }

    std::optional<Book> bk = bookRepo.findBookByISBN(isbn);
    if(bk.has_value()) {
        if(!bookRepo.increaseBookStock(isbn, stock)) {
            std::cerr << "Failed to update stock for ISBN: " << isbn << std::endl;
            return false;
        }
        return true;
    }

    std::string response = bookApiClient.fetchBookByISBN(isbn);
    bk = bookApiClient.parseBook(response, isbn, stock);
    if(!bk.has_value()) {
        std::cerr << "Book not found" << std::endl;
        return false;
    }

    bookRepo.addBook(bk.value());
    return true;
}

bool Library::removeBook(const std::string& isbn) {
    if(!bookRepo.findBookByISBN(isbn).has_value()) {
        std::cerr << "Book not found" << std::endl;
        return false;
    }

    if(borrowRepo.bookHasActiveBorrow(isbn)) {
        std::cerr << "Cannot remove book: it is currently borrowed" << std::endl;
        return false;
    }

    if(penaltyRepo.bookHasUnpaidPenalty(isbn)) {
        std::cerr << "Cannot remove book: it has unpaid penalties" << std::endl;
        return false;
    }

    // Foreign key sırası: önce Fines, sonra BorrowRecords, en son Books silinmeli.
    db.beginTransaction();
    try {
        (void)penaltyRepo.removePenaltiesByISBN(isbn);// kayıt olmaması hata değil
        (void)borrowRepo.removeRecordsByISBN(isbn);
        if(!bookRepo.removeBook(isbn)) {
            db.rollback();
            std::cerr << "Book not found" << std::endl;
            return false;
        }
        db.commit();
    } catch(...) {
        db.rollback();
        throw;
    }
    return true;
}


bool Library::addMember(const Member& m) {
    if(memberRepo.findMemberByID(m.getUserID()).has_value()) {
        std::cerr << "Member already exists" << std::endl;
        return false;
    }

    memberRepo.addMember(m);
    return true;
}

bool Library::removeMember(const std::string& id) {
    if(!memberRepo.findMemberByID(id).has_value()) {
        std::cerr << "Member not found" << std::endl;
        return false;
    }

    if(borrowRepo.memberHasActiveBorrow(id)) {
        std::cerr << "Cannot remove member: they have a borrowed book" << std::endl;
        return false;
    }

    if(penaltyRepo.memberHasUnpaidPenalty(id)) {
        std::cerr << "Cannot remove member: they have unpaid penalties" << std::endl;
        return false;
    }

    // Foreign key sırası: önce Fines, sonra BorrowRecords, en son Members silinmeli.
    db.beginTransaction();
    try {
        (void)penaltyRepo.removePenaltiesByMemberID(id);
        (void)borrowRepo.removeRecordsByMemberID(id);
        if(!memberRepo.removeMember(id)) {
            db.rollback();
            std::cerr << "Member not found" << std::endl;
            return false;
        }
        db.commit();
    } catch(...) {
        db.rollback();
        throw;
    }
    return true;
}


bool Library::borrowBook(const std::string& memberID, const std::string& isbn) {
    if(!memberRepo.findMemberByID(memberID).has_value()) {
        std::cerr << "Member not found" << std::endl;
        return false;
    }

    if(borrowRepo.memberHasActiveBorrow(memberID)) {
        std::cerr << "Member already has a borrowed book" << std::endl;
        return false;
    }

    if(penaltyRepo.memberHasUnpaidPenalty(memberID)) {
        std::cerr << "Member has unpaid penalties" << std::endl;
        return false;
    }

    db.beginTransaction();
    try {
        if(!bookRepo.decreaseStockIfAvailable(isbn)) {
            db.rollback();
            if(!bookRepo.findBookByISBN(isbn).has_value())
                std::cerr << "Book not found" << std::endl;
            else
                std::cerr << "Book is out of stock" << std::endl;
            return false;
        }

        BorrowRecord br(memberID, isbn);
        borrowRepo.startBorrowRecord(br);
        db.commit();
    } catch(...) {
        db.rollback();
        throw;
    }
    return true;
}

bool Library::returnBook(const std::string& memberID, const std::string& isbn) {
    std::optional<BorrowRecord> activeBorrow = borrowRepo.findActiveBorrow(memberID, isbn);
    if(!activeBorrow.has_value()) {
        std::cerr << "No active borrow found for this member and book" << std::endl;
        return false;
    }

    SysClock::time_point returnDate = SysClock::now();

    db.beginTransaction();
    try {
        if(!borrowRepo.markAsReturned(memberID, isbn, returnDate)) {
            db.rollback();
            std::cerr << "No active borrow found for this member and book" << std::endl;
            return false;
        }

        if(!bookRepo.increaseBookStock(isbn, 1)) {
            db.rollback();
            std::cerr << "Failed to update stock for ISBN: " << isbn << std::endl;
            return false;
        }

        createPenaltyIfLate(activeBorrow.value(), returnDate);
        db.commit();
    } catch(...) {
        db.rollback();
        throw;
    }
    return true;
}

void Library::createPenaltyIfLate(const BorrowRecord& br, const SysClock::time_point& returnDate) {
    if(returnDate <= br.getDueDate())
        return;

    SysClock::duration diff = returnDate - br.getDueDate();
    int hours = std::chrono::ceil<std::chrono::hours>(diff).count();
    int days = (hours + 23) / 24;// başlamış her gün tam gün sayılır
    int amount = days * dailyPenalty;

    PenaltyRecord pr(br.getRecordID(), amount, returnDate, std::nullopt);
    penaltyRepo.startPenaltyRecord(pr);
}

bool Library::payPenalty(int recordID) {
    std::optional<PenaltyRecord> penalty = penaltyRepo.findPenaltyByRecordID(recordID);
    if(!penalty.has_value()) {
        std::cerr << "Penalty not found" << std::endl;
        return false;
    }

    if(penalty->getPaidAt().has_value()) {
        std::cerr << "Penalty is already paid" << std::endl;
        return false;
    }

    if(!penaltyRepo.markAsPaid(recordID, SysClock::now())) {
        std::cerr << "Failed to pay penalty" << std::endl;
        return false;
    }
    return true;
}


void Library::displayBooks(int limit, int offset) const {
    if(limit <= 0 || offset < 0) {
        std::cerr << "Invalid limit or offset" << std::endl;
        return;
    }
    std::vector<Book> bk;
    bookRepo.fetchBooks(bk, limit, offset);
    if(bk.empty()) {
        std::cout << "No books to display" << std::endl;
        return;
    }
    for(const Book& b : bk) {
        std::cout << b.getTitle() << " | "
                  << b.getAuthor() << " | "
                  << b.getISBN() << " | "
                  << b.getCategory() << " | "
                  << b.getAvailableStock() << std::endl;
    }
}

void Library::displayMembers(int limit, int offset) const {
    if(limit <= 0 || offset < 0) {
        std::cerr << "Invalid limit or offset" << std::endl;
        return;
    }
    std::vector<Member> mem;
    memberRepo.fetchMembers(mem, limit, offset);
    if(mem.empty()) {
        std::cout << "No members to display" << std::endl;
        return;
    }
    for(const Member& m : mem) {
        std::cout << m.getName() << " | "
                  << m.getUserID() << " | "
                  << m.getNumber() << " | "
                  << m.getMail() << std::endl;
    }
}

void Library::displayBorrowRecords(int limit, int offset) const {
    if(limit <= 0 || offset < 0) {
        std::cerr << "Invalid limit or offset" << std::endl;
        return;
    }
    std::vector<BorrowRecord> br;
    borrowRepo.fetchBorrowRecords(br, limit, offset);
    if(br.empty()) {
        std::cout << "No borrow records to display" << std::endl;
        return;
    }
    for(const BorrowRecord& r : br) {
        std::optional<SysClock::time_point> returnDate = r.getReturnDate();

        std::cout << r.getRecordID() << " | "
                  << r.getUserID() << " | "
                  << r.getBorrowedBookID() << " | "
                  << timeToString(r.getBorrowDate()) << " | "
                  << timeToString(r.getDueDate()) << " | "
                  << (returnDate.has_value() ? timeToString(returnDate.value()) : "Not returned")
                  << std::endl;
    }
}

void Library::displayPenalties(int limit, int offset) const {
    if(limit <= 0 || offset < 0) {
        std::cerr << "Invalid limit or offset" << std::endl;
        return;
    }
    std::vector<PenaltyRecord> pr;
    penaltyRepo.fetchPenaltyRecords(pr, limit, offset);
    if(pr.empty()) {
        std::cout << "No penalties to display" << std::endl;
        return;
    }
    for(const PenaltyRecord& p : pr) {
        std::optional<SysClock::time_point> paidAt = p.getPaidAt();

        std::cout << p.getRecordID() << " | "
                  << p.getPenaltyAmount() << " | "
                  << timeToString(p.getCreatedAt()) << " | "
                  << (paidAt.has_value() ? timeToString(paidAt.value()) : "Unpaid")
                  << std::endl;
    }
}

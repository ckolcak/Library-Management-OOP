#include "Library.h"
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>

struct InputClosed {};

std::string readLine(const std::string& prompt) {
    std::string line;
    while(true) {
        std::cout << prompt;
        if(!std::getline(std::cin, line))
            throw InputClosed{};

        const std::size_t first = line.find_first_not_of(" \t\r");
        if(first != std::string::npos) {
            const std::size_t last = line.find_last_not_of(" \t\r");
            return line.substr(first, last - first + 1);
        }
        std::cout << "Bos birakilamaz.\n";
    }
}

int readInt(const std::string& prompt, int min, int max = std::numeric_limits<int>::max()) {
    while(true) {
        const std::string text = readLine(prompt);
        try {
            std::size_t used = 0;
            const int value = std::stoi(text, &used);
            if(used == text.size() && value >= min && value <= max)
                return value;
        } catch(const std::logic_error&) {
        }
        std::cout << "Gecersiz sayi, tekrar dene.\n";
    }
}
std::string readISBN() {
    while(true) {
        const std::string text = readLine("ISBN: ");
        std::string isbn;
        bool valid = true;
        for(char c : text) {
            if(c == '-' || c == ' ')
                continue;
            if((c >= '0' && c <= '9') || c == 'X' || c == 'x')
                isbn += (c == 'x') ? 'X' : c;
            else
                valid = false;
        }
        if(valid && (isbn.size() == 10 || isbn.size() == 13))
            return isbn;
        std::cout << "ISBN 10 ya da 13 haneli olmali.\n";
    }
}

void printMenu() {
    std::cout << "\n===== KUTUPHANE =====\n"
              << " 1) Kitap ekle\n"
              << " 2) Kitap sil\n"
              << " 3) Kitaplari goster\n"
              << " 4) Uye ekle\n"
              << " 5) Uye sil\n"
              << " 6) Uyeleri goster\n"
              << " 7) Odunc ver\n"
              << " 8) Iade al\n"
              << " 9) Odunc kayitlarini goster\n"
              << "10) Cezalari goster\n"
              << "11) Ceza ode\n"
              << " 0) Cikis\n";
}

void report(bool success, const std::string& message) {
    if(success)
        std::cout << message << "\n";
}

void handleChoice(Library& library, int choice) {
    constexpr int listLimit = 100;

    switch(choice) {
        case 1: {
            const std::string isbn = readISBN();
            const int stock = readInt("Adet: ", 1);
            report(library.addBookByISBN(isbn, stock), "Kitap eklendi.");
            break;
        }
        case 2:
            report(library.removeBook(readISBN()), "Kitap silindi.");
            break;
        case 3:
            std::cout << "Baslik | Yazar | ISBN | Kategori | Stok\n";
            library.displayBooks(listLimit, 0);
            break;
        case 4: {
            const std::string id = readLine("Uye ID: ");
            const std::string name = readLine("Ad soyad: ");
            const std::string number = readLine("Telefon: ");
            const std::string mail = readLine("E-posta: ");
            report(library.addMember(Member(id, name, number, mail)), "Uye eklendi.");
            break;
        }
        case 5:
            report(library.removeMember(readLine("Uye ID: ")), "Uye silindi.");
            break;
        case 6:
            std::cout << "Ad | ID | Telefon | E-posta\n";
            library.displayMembers(listLimit, 0);
            break;
        case 7: {
            const std::string memberID = readLine("Uye ID: ");
            const std::string isbn = readISBN();
            report(library.borrowBook(memberID, isbn), "Kitap odunc verildi.");
            break;
        }
        case 8: {
            const std::string memberID = readLine("Uye ID: ");
            const std::string isbn = readISBN();
            report(library.returnBook(memberID, isbn), "Kitap iade alindi.");
            break;
        }
        case 9:
            std::cout << "Kayit no | Uye ID | ISBN | Alis | Son tarih | Iade\n";
            library.displayBorrowRecords(listLimit, 0);
            break;
        case 10:
            std::cout << "Kayit no | Tutar | Olusturulma | Odeme\n";
            library.displayPenalties(listLimit, 0);
            break;
        case 11:
            report(library.payPenalty(readInt("Kayit no: ", 1)), "Ceza odendi.");
            break;
    }
}

int main() {
    try {
        Library library;

        while(true) {
            printMenu();
            const int choice = readInt("Secim: ", 0, 11);
            if(choice == 0)
                break;
            try {
                handleChoice(library, choice);
            } catch(const std::exception& e) {
                std::cerr << "Hata: " << e.what() << std::endl;
            }
        }
    } catch(const InputClosed&) {
        std::cout << "\n";
    } catch(const std::exception& e) {
        std::cerr << "Fatal error: " << e.what() << std::endl;
        return 1;
    }

    std::cout << "Gorusuruz!\n";
    return 0;
}
// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *  Copyright (C) 2026 Prism Launcher contributors
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include <QFile>
#include <QTemporaryDir>
#include <QTest>

#include <minecraft/mod/ModFolderOrganization.h>
#include <minecraft/mod/Resource.h>

#include "modplatform/ModIndex.h"

class ModFolderOrganizationTest : public QObject {
    Q_OBJECT

   private:
    static Resource makeResource(const QTemporaryDir& dir, const QString& fileName)
    {
        QFile file(dir.filePath(fileName));
        file.open(QIODevice::WriteOnly);
        file.write("test");
        file.close();
        return Resource(QFileInfo(dir.filePath(fileName)));
    }

   private slots:
    void testTreeOperations()
    {
        QTemporaryDir dir;
        ModFolderOrganization org(dir.filePath("mod-folders.json"));
        QVERIFY(org.load());

        const auto create = org.createFolder("Create");
        const auto addons = org.createFolder("Addons", create);
        const auto visuals = org.createFolder("Visuals");
        QVERIFY(!create.isEmpty());
        QVERIFY(!addons.isEmpty());
        QVERIFY(!visuals.isEmpty());

        QCOMPARE(org.childIds({}), QStringList({ create, visuals }));
        QCOMPARE(org.childIds(create), QStringList({ addons }));
        QCOMPARE(org.subtreeIds(create), QStringList({ create, addons }));
        QVERIFY(org.isDescendant(addons, create));
        QVERIFY(!org.isDescendant(create, addons));

        QVERIFY(!org.isNameAvailable({}, "create"));
        QVERIFY(org.isNameAvailable({}, "Create", create));
        QCOMPARE(org.uniqueName({}, "Create"), QStringLiteral("Create 2"));

        QVERIFY(org.renameFolder(visuals, "Visuals 2"));
        QVERIFY(!org.renameFolder(visuals, "Create"));
        QCOMPARE(org.folderName(visuals), QStringLiteral("Visuals 2"));

        // Moving a folder into its own subtree must be rejected.
        QVERIFY(!org.moveFolder(create, addons));
        QVERIFY(org.moveFolder(addons, visuals));
        QCOMPARE(org.folder(addons)->parentId, visuals);
        QCOMPARE(org.subtreeIds(visuals), QStringList({ visuals, addons }));
    }

    void testFolderOrdering()
    {
        QTemporaryDir dir;
        ModFolderOrganization org(dir.filePath("mod-folders.json"));
        QVERIFY(org.load());

        const auto a = org.createFolder("A");
        const auto b = org.createFolder("B");
        const auto c = org.createFolder("C");
        const auto a1 = org.createFolder("A1", a);
        const auto a2 = org.createFolder("A2", a);

        QCOMPARE(org.childIds({}), QStringList({ a, b, c }));
        QCOMPARE(org.childIds(a), QStringList({ a1, a2 }));

        // Reorder top-level folders.
        QVERIFY(org.moveFolderRelative(c, a, false));
        QCOMPARE(org.childIds({}), QStringList({ c, a, b }));
        QVERIFY(org.moveFolderRelative(c, b, true));
        QCOMPARE(org.childIds({}), QStringList({ a, b, c }));

        // Reorder subfolders.
        QVERIFY(org.moveFolderRelative(a2, a1, false));
        QCOMPARE(org.childIds(a), QStringList({ a2, a1 }));

        // Move B below A1: B becomes a subfolder of A.
        QVERIFY(org.moveFolderRelative(b, a1, true));
        QCOMPARE(org.childIds(a), QStringList({ a2, a1, b }));
        QCOMPARE(org.childIds({}), QStringList({ a, c }));

        // A folder cannot be moved relative to its own descendant.
        QVERIFY(!org.moveFolderRelative(a, a1, true));

        // Order must survive a save/load round-trip.
        ModFolderOrganization reloaded(dir.filePath("mod-folders.json"));
        QVERIFY(reloaded.load());
        QCOMPARE(reloaded.childIds({}), QStringList({ a, c }));
        QCOMPARE(reloaded.childIds(a), QStringList({ a2, a1, b }));
    }

    void testAssignmentsAndMigration()
    {
        QTemporaryDir dir;
        ModFolderOrganization org(dir.filePath("mod-folders.json"));
        QVERIFY(org.load());

        const auto create = org.createFolder("Create");
        Resource mod = makeResource(dir, "example-1.2.3.jar");
        QCOMPARE(ModFolderOrganization::normalizedFileName(mod), QStringLiteral("example-1.2.3.jar"));
        QCOMPARE(ModFolderOrganization::fileKey(mod), QStringLiteral("f:example-1.2.3.jar"));
        QVERIFY(ModFolderOrganization::metadataKey(mod).isEmpty());

        org.assignResource(mod, create);
        QCOMPARE(org.folderForResource(mod), create);

        // Simulate metadata becoming available: the assignment should migrate.
        Metadata::ModStruct meta;
        meta.slug = "example";
        meta.filename = "example-1.2.3.jar";
        meta.provider = ModPlatform::ResourceProvider::MODRINTH;
        meta.projectId = QStringLiteral("project123");
        mod.setMetadata(meta);
        QVERIFY(!ModFolderOrganization::metadataKey(mod).isEmpty());
        QCOMPARE(org.folderForResource(mod), create);

        // Reload from disk and check persistence.
        ModFolderOrganization reloaded(dir.filePath("mod-folders.json"));
        QVERIFY(reloaded.load());
        Resource same = makeResource(dir, "example-1.2.3.jar");
        same.setMetadata(meta);
        QCOMPARE(reloaded.folderForResource(same), create);
        QCOMPARE(reloaded.folderName(create), QStringLiteral("Create"));

        // Assigning to the pool clears the membership.
        org.assignResource(mod, {});
        QVERIFY(org.folderForResource(mod).isEmpty());

        // Disabled filename normalization.
        Resource disabled = makeResource(dir, "other.jar.disabled");
        QCOMPARE(ModFolderOrganization::normalizedFileName(disabled), QStringLiteral("other.jar"));
    }

    void testDeleteFolderAndScope()
    {
        QTemporaryDir dir;
        ModFolderOrganization org(dir.filePath("mod-folders.json"));
        QVERIFY(org.load());

        const auto create = org.createFolder("Create");
        const auto addons = org.createFolder("Addons", create);
        const auto visuals = org.createFolder("Visuals");

        Resource mod = makeResource(dir, "mod.jar");
        org.assignResource(mod, addons);
        org.setSelectedScope(addons);

        const auto removed = org.deleteFolder(create);
        QCOMPARE(removed.size(), 2);
        QVERIFY(removed.contains(create));
        QVERIFY(removed.contains(addons));
        QVERIFY(!org.hasFolder(create));
        QVERIFY(!org.hasFolder(addons));
        QVERIFY(org.hasFolder(visuals));
        // Deleting the folder drops assignments to it and resets the scope.
        QVERIFY(org.folderForResource(mod).isEmpty());
        QCOMPARE(org.selectedScope(), QString());

        ModFolderOrganization reloaded(dir.filePath("mod-folders.json"));
        QVERIFY(reloaded.load());
        QVERIFY(!reloaded.hasFolder(create));
        QVERIFY(reloaded.hasFolder(visuals));
    }

    void testCorruptedFile()
    {
        QTemporaryDir dir;
        const auto path = dir.filePath("mod-folders.json");
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("{ not valid json");
        file.close();

        ModFolderOrganization org(path);
        QVERIFY(!org.load());
        QVERIFY(org.folders().isEmpty());
        // Must still be able to use and save a fresh organization.
        const auto id = org.createFolder("Create");
        QVERIFY(!id.isEmpty());
        ModFolderOrganization reloaded(path);
        QVERIFY(reloaded.load());
        QCOMPARE(reloaded.folderName(id), QStringLiteral("Create"));
    }
};

QTEST_GUILESS_MAIN(ModFolderOrganizationTest)
#include "ModFolderOrganization_test.moc"

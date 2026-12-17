/**************************************************************
 * 
 * Licensed to the Apache Software Foundation (ASF) under one
 * or more contributor license agreements.  See the NOTICE file
 * distributed with this work for additional information
 * regarding copyright ownership.  The ASF licenses this file
 * to you under the Apache License, Version 2.0 (the
 * "License"); you may not use this file except in compliance
 * with the License.  You may obtain a copy of the License at
 * 
 *   http://www.apache.org/licenses/LICENSE-2.0
 * 
 * Unless required by applicable law or agreed to in writing,
 * software distributed under the License is distributed on an
 * "AS IS" BASIS, WITHOUT WARRANTIES OR CONDITIONS OF ANY
 * KIND, either express or implied.  See the License for the
 * specific language governing permissions and limitations
 * under the License.
 * 
 *************************************************************/

package fvt.uno.sw;

import static org.junit.Assert.*;
import static org.openoffice.test.common.Testspace.*;

import org.junit.After;
import org.junit.Before;
import org.junit.Test;
import org.openoffice.test.uno.UnoApp;

import com.sun.star.beans.PropertyValue;
import com.sun.star.beans.XPropertySet;
import com.sun.star.container.XNameContainer;
import com.sun.star.lang.XComponent;
import com.sun.star.script.XLibraryContainer;
import com.sun.star.script.XLibraryContainerPassword;
import com.sun.star.uno.UnoRuntime;

/**
 * Documents saved by the office must pass its own checks of the zip package.
 */
public class PackageTest {
	private static final String LIBRARY = "Library1";

	private UnoApp unoApp = new UnoApp();
	private XComponent document = null;
	private XLibraryContainer libraries = null;

	@Before
	public void setUp() throws Exception {
		unoApp.start();
		document = unoApp.newDocument("swriter");
		libraries = getLibraries();
		libraries.createLibrary(LIBRARY);
	}

	@After
	public void tearDown() throws Exception {
		unoApp.close();
	}

	/**
	 * The name of a module is the name of its file in the package.
	 */
	@Test
	public void testNonAsciiEntryName() throws Exception {
		String module = "\u30e2\u30b8\u30e5\u30fc\u30eb";
		insertModule(module);
		saveAndReload();
		libraries.loadLibrary(LIBRARY);
		assertTrue("The module is in the reloaded document", getLibrary().hasByName(module));
	}

	/**
	 * Only the library is encrypted, not the content of the document.
	 */
	@Test
	public void testLibraryWithPassword() throws Exception {
		insertModule("Module1");
		getPasswords().changeLibraryPassword(LIBRARY, "", "password");
		saveAndReload();
		assertTrue("The library has a password", getPasswords().isLibraryPasswordProtected(LIBRARY));
		assertTrue("The password is accepted", getPasswords().verifyLibraryPassword(LIBRARY, "password"));
	}

	private void insertModule(String name) throws Exception {
		getLibrary().insertByName(name, "Sub Main\nEnd Sub\n");
	}

	private void saveAndReload() throws Exception {
		String path = getPath("temp/PackageTest.odt");
		getFile("temp").mkdirs();
		PropertyValue filter = new PropertyValue();
		filter.Name = "FilterName";
		filter.Value = "writer8";
		unoApp.saveDocument(document, path, filter);
		unoApp.closeDocument(document);
		document = unoApp.loadDocument(path);
		assertNotNull("The saved document can be opened", document);
		libraries = getLibraries();
	}

	private XLibraryContainer getLibraries() throws Exception {
		XPropertySet properties = UnoRuntime.queryInterface(XPropertySet.class, document);
		return UnoRuntime.queryInterface(XLibraryContainer.class, properties.getPropertyValue("BasicLibraries"));
	}

	private XNameContainer getLibrary() throws Exception {
		return UnoRuntime.queryInterface(XNameContainer.class, libraries.getByName(LIBRARY));
	}

	private XLibraryContainerPassword getPasswords() {
		return UnoRuntime.queryInterface(XLibraryContainerPassword.class, libraries);
	}
}
